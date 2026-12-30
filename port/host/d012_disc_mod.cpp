// A disc mod switched on and off (d012_disc_mod.hpp).
//
// The player chooses the mod as its makers hand it out: a patch to the disc
// (.xdelta, VCDIFF) or a disc image already patched (.iso). A patch is applied
// once to the game's own disc image, and an image is compared with it; either
// way only the sectors the mod changes are kept, in
// data/disc-mods/<name>.pkdisc (PortableKit's disc_patch.hpp). The game then
// reads that file as the modded disc, taking every other sector from its own
// image. No second image and no patching tool. The code the mod changes is
// then found and compiled in the same go (d012_mod_code.cpp), except for a mod
// that is playing as it is prepared again: that waits for the next start.
//
// Online, a mod's disc is known by its identity (the sectors it changes,
// whichever way it was prepared): its copies meet only copies playing the same
// mod (PortableKit's adhoc_version_tag()), and fight only them
// (d012_comm_battle.cpp).
//
// The setup can ask for the mod too, so that the game's first start plays it:
// the setup's screens once the disc is set up (ask_at_setup), the Windows
// setup on a page of its own (--prepare-disc-mod, prepare_from_command_line).
// The file chosen on the screens waits in settings.ini (disc_mod.setup_file)
// until the game's own code is compiled, which finding the mod's code needs,
// so a setup stopped before that goes on with it at the next start.
//
// settings.ini keeps the mod (disc_mod.image: the .pkdisc or the .iso) and the
// switch (disc_mod.enabled, "1" or "0"). Both are read once, when the game
// starts: the game's code is set up for one disc, so a change takes a restart,
// which the Disc mods page offers. D012_PATCHED_DISC and D012_NO_PATCHED_DISC
// (PortableKit) decide over settings.ini for a test run.
//
// A mod that is switched on may still not play: its prepared file is gone, or
// the disc image it was prepared from was moved or replaced. The game then
// starts from its own disc. The page says why, both after such a start and as
// the mod is switched on (why_not_playable), and offers no restart, which
// would end the same way.
// D012_TEST_DISC_PATCH=<patch> prepares that patch as the game starts, logs
// the result and goes on: a test of the preparation without the menu.
//
// A modded disc keeps its saves and downloadable content apart from the
// game's own, in the memory stick folder ms0-patched beside ms0 (PortableKit's
// main.cpp): a mod may store what the game's own code cannot read.
//
// MIT licence; see port/README.md.

#include "d012_disc_mod.hpp"

#include "adhoc/session.hpp"
#include "disc_patch.hpp"
#include "install/user_data.hpp"
#include "patched_edition.hpp"
#if defined(D012_INSTALLER_BUILD)
#include "d012_compile_screens.hpp"
#include "d012_mod_code.hpp"
#endif
#include "profile.hpp"

#if defined(PORTABLEKIT_HAS_RENDERER)
#include "imgui.h"
#include "ui/file_browser.hpp"
#include "ui/layer.hpp"
#include "ui/ui.hpp"
#include "ui/widgets.hpp"

#include "install/installer.hpp"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

namespace d012::disc_mod {
namespace {

constexpr const char *kImageKey = "disc_mod.image";
constexpr const char *kEnabledKey = "disc_mod.enabled";
constexpr const char *kSetupKey = "disc_mod.setup_file";
constexpr const char *kLayerExtension = ".pkdisc";

struct State {
    std::mutex lock;
    bool read = false;
    std::filesystem::path image;  // as settings.ini has it now
    bool enabled = false;         // as settings.ini has it now
    std::filesystem::path playing;  // what this start plays; empty: the game's own disc
    std::string problem;            // why the mod cannot play though it is switched on, for the player
};
State &state() {
    static State s;
    return s;
}

std::filesystem::path data_directory() { return portablekit::install::user_data_directory(); }

void read_settings(State &s) {
    if (s.read) return;
    s.read = true;
    const auto entries = portablekit::install::read_settings_file(data_directory());
    if (const auto found = entries.find(kImageKey); found != entries.end() && !found->second.empty()) {
        s.image = portablekit::install::path_from_utf8(found->second);
        if (s.image.is_relative()) s.image = data_directory() / s.image;
    }
    const auto enabled = entries.find(kEnabledKey);
    s.enabled = enabled != entries.end() && enabled->second == "1";
}

void save_setting(const char *key, const std::string &value) {
    const auto dir = data_directory();
    auto entries = portablekit::install::read_settings_file(dir);
    entries[key] = value;
    portablekit::install::write_settings_file(dir, entries);
}

// The game's own disc image: what this start reads, or, in the setup, which
// comes before that, the one set up.
std::filesystem::path game_disc() {
    if (const std::filesystem::path disc = portablekit::patched::release_disc(); !disc.empty()) return disc;
    const auto installed = portablekit::install::find_installation(data_directory());
    return installed ? installed->disc_image : std::filesystem::path();
}

// Why `file` cannot be the mod; empty when it can. A patch is checked as it is
// applied; a disc image here (the game's, a plain executable).
std::string problem_with(const std::filesystem::path &file) {
    if (portablekit::disc_patch::is_patch_file(file)) return {};
    const std::string name = portablekit::install::path_to_utf8(file.filename());
    std::string why;
    if (!portablekit::patched::open(file, why)) return name + ": " + why + ".";
    // Another region's disc would differ in nearly every sector.
    const auto mod_disc = portablekit::install::disc_id_of(file);
    const auto own_disc = portablekit::install::disc_id_of(game_disc());
    if (mod_disc && own_disc && *mod_disc != *own_disc)
        return name + ": it is made from another release of the game (" + *mod_disc + "); yours is " + *own_disc + ".";
    return {};
}

// Why the chosen mod cannot be played; empty when it can. Reads its prepared
// file, so not for every frame.
std::string why_not_playable(const std::filesystem::path &image) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(image, ec))
        return "The mod's prepared file is no longer at " + portablekit::install::path_to_utf8(image) + ".";
    std::string why;
    if (portablekit::patched::open(image, why)) return {};
    return "The mod cannot be played: " + why + ".";
}

// What the player calls the mod: a prepared patch by its patch's name.
std::string mod_name(const std::filesystem::path &path) {
    if (path.empty()) return "Not set";
    if (path.extension() == kLayerExtension) return portablekit::install::path_to_utf8(path.stem());
    return portablekit::install::path_to_utf8(path.filename());
}

std::string megabytes(std::uint64_t bytes) { return std::to_string((bytes + (1u << 19)) >> 20) + " MB"; }

void choose(const std::filesystem::path &image) {
    State &s = state();
    {
        std::lock_guard guard(s.lock);
        s.image = image;
        s.problem.clear();  // just prepared
    }
    save_setting(kImageKey, portablekit::install::path_to_utf8(image));
    std::cout << "[disc mod] mod " << portablekit::install::path_to_utf8(image) << std::endl;
}

// A patch applied to the game's own disc, on a thread of its own.
struct Preparation {
    std::mutex lock;
    std::thread worker;
    std::atomic<bool> running{false};
    portablekit::disc_patch::Progress progress;
    std::string name;
    bool image = false;  // a patched disc image, not a patch
    std::string error;   // for the player, once it failed
    std::string done;    // for the player, once it is ready
    bool compiling = false;  // the mod is prepared; its code is being made
    std::string step;        // of the compile
    unsigned percent = 0u;
    ~Preparation() {
        progress.cancel = true;
        if (worker.joinable()) worker.join();
    }
};
Preparation &preparation() {
    static Preparation p;
    return p;
}

// Applies `patch` to the game's own disc, or compares a patched disc image
// with it (synchronously); empty on success, else why not. `summary` says what
// was kept.
std::optional<std::string> prepare_now(const std::filesystem::path &patch, portablekit::disc_patch::Progress &progress,
                                       std::filesystem::path &out, std::string &summary) {
    const std::filesystem::path release = game_disc();
    if (release.empty()) return std::string("The game's own disc image is not known.");
    out = data_directory() / "disc-mods" / patch.stem();
    out += kLayerExtension;
    const bool image = !portablekit::disc_patch::is_patch_file(patch);
    const auto started = std::chrono::steady_clock::now();
    const portablekit::disc_patch::Result result =
        image ? portablekit::disc_patch::prepare_image(patch, release, out, progress)
              : portablekit::disc_patch::prepare(patch, release, out, progress);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::cout << "[disc mod] " << portablekit::install::path_to_utf8(patch.filename()) << ": "
              << (result.ok ? "prepared" : "not prepared") << " in " << seconds << " s; " << result.windows
              << " windows, " << result.mismatched << " checksums differ, " << result.changed_sectors
              << " sectors changed (" << result.zero_sectors << " emptied)"
              << (result.message.empty() ? "" : "; " + result.message) << std::endl;
    if (!result.ok) return result.message;
    std::string why;
    const std::optional<portablekit::patched::Edition> edition = portablekit::patched::open(out, why);
    if (!edition) {
        std::error_code ec;
        std::filesystem::remove(out, ec);
        return "The patched disc cannot be played: " + why + ".";
    }
    std::cout << "[disc mod] identity " << edition->identity << std::endl;
    summary = megabytes((result.changed_sectors - result.zero_sectors) * 2048u) +
              " of changes, kept beside your disc." + (image ? " The disc image itself is no longer needed." : "") +
              (result.message.empty() ? "" : " " + result.message);
    return std::nullopt;
}

// Finds and compiles the code the prepared mod changes, on the preparation's
// thread. What to add to its summary, for the player.
std::string compile_code([[maybe_unused]] const std::filesystem::path &disc) {
#if defined(D012_INSTALLER_BUILD) && !defined(PORTABLEKIT_ANDROID_APP)
    {
        State &s = state();
        std::lock_guard guard(s.lock);
        if (s.playing == disc) return " Its code is compiled at the next start.";
    }
    Preparation &p = preparation();
    {
        std::lock_guard guard(p.lock);
        p.compiling = true;
    }
    std::string why;
    const mod_code::Outcome outcome = mod_code::compile(
        disc,
        [&p](const std::string &message, unsigned percent) {
            std::lock_guard guard(p.lock);
            p.step = message;
            p.percent = percent;
        },
        [&p] { return p.progress.cancel.load(); }, why);
    switch (outcome) {
    case mod_code::Outcome::Done: std::cout << "[disc mod] the mod's code is compiled" << std::endl; return {};
    case mod_code::Outcome::Cancelled:
        std::cout << "[disc mod] compiling the mod's code cancelled" << std::endl;
        return " Its code is compiled at the next start.";
    case mod_code::Outcome::Failed: break;
    }
    std::cout << "[disc mod] the mod's code is not compiled: " << why << std::endl;
    return " Its code could not be compiled, so it runs slower. The next start tries again.";
#else
    return {};
#endif
}

void start_preparation(const std::filesystem::path &patch) {
    Preparation &p = preparation();
    if (p.running) return;
    if (p.worker.joinable()) p.worker.join();
    p.progress.done = 0u;
    p.progress.total = 0u;
    p.progress.cancel = false;
    {
        std::lock_guard guard(p.lock);
        p.name = portablekit::install::path_to_utf8(patch.filename());
        p.image = !portablekit::disc_patch::is_patch_file(patch);
        p.error.clear();
        p.done.clear();
        p.compiling = false;
        p.step.clear();
        p.percent = 0u;
    }
    p.running = true;
    p.worker = std::thread([patch] {
        Preparation &p = preparation();
        std::filesystem::path out;
        std::string summary;
        const std::optional<std::string> error = prepare_now(patch, p.progress, out, summary);
        if (!error) {
            choose(out);
            summary += compile_code(out);
        }
        {
            std::lock_guard guard(p.lock);
            if (error) p.error = *error == "Cancelled" ? "Cancelled. Nothing was kept." : *error;
            else p.done = summary;
        }
        p.running = false;
    });
}

#if defined(PORTABLEKIT_HAS_RENDERER) && !defined(PORTABLEKIT_ANDROID_APP)
namespace ui = portablekit::ui;

struct Picker {
    std::unique_ptr<ui::FileBrowser> browser;
    std::filesystem::path folder;
    std::string error;
    bool preparing = false;  // the panel shows the preparation
    bool offered = false;    // and the finished mod's row has had the focus
};
Picker &picker() {
    static Picker p;
    return p;
}

ui::FileBrowser::Options browser_options() {
    ui::FileBrowser::Options options;
    options.extensions = {".xdelta", ".vcdiff", ".iso"};
    options.filter_name = ".xdelta and .iso";
    options.listed_name = "patches (.xdelta) and disc images (.iso)";
    options.empty_note = "No folders, patches or disc images here.";
    return options;
}

// The preparation's part of the panel; false once the player closed it.
bool preparation_frame(bool back) {
    Preparation &p = preparation();
    std::string name, error, done;
    bool image = false, compiling = false;
    std::string step;
    unsigned percent = 0u;
    {
        std::lock_guard guard(p.lock);
        compiling = p.compiling;
        step = p.step;
        percent = p.percent;
        name = p.name;
        image = p.image;
        error = p.error;
        done = p.done;
    }
    ui::begin_panel("##disc-mod", "Preparing the mod", "Disc mod", true);
    ui::begin_content();
    bool close = false, offers = false;
    if (p.running && compiling) {
        ui::paragraph("Compiling the code " + name + " changes. This takes a minute or two, once for each version of "
                      "the mod.");
        ui::progress_bar(static_cast<float>(percent) / 100.0f, std::to_string(percent) + "%");
        ui::paragraph(step.empty() ? std::string("Starting…") : step, ui::colors::kTextDim);
        if (back) p.progress.cancel = true;
    } else if (p.running) {
        const std::uint64_t made = p.progress.done, total = p.progress.total;
        ui::paragraph(image ? "Comparing " + name + " with your copy of the game's disc. Only what differs is kept; "
                              "this takes a minute or less."
                            : "Applying " + name + " to your copy of the game's disc. Only what it changes is kept; "
                              "this takes a minute or less.");
        ui::progress_bar(total != 0u ? static_cast<float>(made) / static_cast<float>(total) : 0.0f,
                         total != 0u ? megabytes(made) + " of " + megabytes(total) : std::string("Reading the patch…"));
        if (back) p.progress.cancel = true;
    } else if (!error.empty()) {
        ui::paragraph(name + ": " + error, ui::colors::kDanger);
    } else {
        ui::paragraph(name + " is ready: " + done);
        offers = true;
        ui::RowOptions play;
        play.description = "Closes the game and starts it again with the mod. Progress since your last save is lost. "
                           "Play the modded disc on the Disc mods page turns the mod off again.";
        ImGui::Spacing();
        if (!std::exchange(picker().offered, true)) ui::focus_next_row();
        if (ui::button_row("Restart and play the mod", play)) {
            {
                State &s = state();
                std::lock_guard guard(s.lock);
                s.enabled = true;
            }
            save_setting(kEnabledKey, "1");
            portablekit::install::request_restart_on_exit();
            // The game's next flip quits, and it flips once this panel is closed.
            ui::request_quit();
            close = true;
        }
    }
    ui::begin_footer();
    if (offers) ui::hints({{ui::Control::Confirm, "Select"}, {ui::Control::Back, "Close"}});
    else ui::hints({{ui::Control::Back, p.running ? "Cancel" : "Close"}});
    ui::end_panel();
    return p.running || !(back || close);
}

bool picker_frame() {
    Picker &p = picker();
    ui::Layer &layer = ui::Layer::get();
    const bool back = layer.take_back();
    const ImGuiKey cancel = layer.confirm_south() ? ImGuiKey_GamepadFaceRight : ImGuiKey_GamepadFaceDown;
    const bool pad_back = ImGui::IsKeyPressed(cancel, false);
    if (p.preparing) {
        if (preparation_frame(back || pad_back)) return true;
        p.preparing = false;
        return false;
    }
    if (!p.browser) p.browser = std::make_unique<ui::FileBrowser>(p.folder, browser_options());
    std::optional<std::filesystem::path> dropped = layer.take_dropped_file();
    ui::begin_panel("##disc-mod", "Choose the mod", "Disc mod", true);
    ui::begin_content();
    if (!p.error.empty()) ui::paragraph(p.error, ui::colors::kDanger);
    const ui::FileBrowser::Result result = p.browser->frame(back || pad_back);
    layer.set_description("The mod as its makers hand it out: its patch to the disc (.xdelta), or a disc image "
                          "already patched (.iso). A patch is applied to your copy of the game's disc.");
    ui::begin_footer();
    ui::hints({{ui::Control::Confirm, "Open"}, {ui::Control::Back, "Up a folder"}});
    ui::end_panel();
    if (result == ui::FileBrowser::Result::Browsing && !dropped) return true;
    p.folder = p.browser->folder();
    if (result == ui::FileBrowser::Result::Cancelled && !dropped) {
        p.browser.reset();
        p.error.clear();
        return false;
    }
    const std::filesystem::path chosen = dropped ? *dropped : p.browser->chosen();
    p.browser.reset();
    // A disc image is checked first, then kept as a layer as a patch is.
    p.error = problem_with(chosen);
    if (!p.error.empty()) return true;
    p.preparing = true;
    p.offered = false;
    start_preparation(chosen);
    return true;
}
#endif

#if defined(PORTABLEKIT_HAS_RENDERER)
// The settings' Disc mods page, between Cheats and System.
void page_rows() {
    namespace ui = portablekit::ui;
    State &s = state();
    std::filesystem::path image, playing;
    std::string problem;
    bool enabled = false;
    {
        std::lock_guard guard(s.lock);
        read_settings(s);
        image = s.image;
        enabled = s.enabled;
        playing = s.playing;
        problem = s.problem;
    }
    ui::section("Disc mod");
    ui::info_row("Playing", playing.empty() ? std::string("The game's own disc") : mod_name(playing));

    ui::RowOptions choose_row;
    choose_row.description = "A mod that patches the game's disc, such as Emendatus: its patch (.xdelta) or a disc "
                             "image already patched (.iso). The code it changes is compiled right away, which takes a "
                             "minute or two.";
#if defined(PORTABLEKIT_ANDROID_APP)
    choose_row.disabled = true;
    choose_row.note = "Not on Android yet";
#endif
    ui::info_row("Mod", mod_name(image));
    if (ui::button_row("Choose the mod…", choose_row)) {
#if !defined(PORTABLEKIT_ANDROID_APP)
        Picker &p = picker();
        if (p.folder.empty())
            p.folder = image.empty() || image.extension() == kLayerExtension ? ui::FileBrowser::home()
                                                                             : image.parent_path();
        p.preparing = preparation().running.load();
        // The browser shows over the game once the menu is closed.
        ui::open_panel_over_game(&picker_frame);
        ui::request_menu_close();
#endif
    }

    ui::RowOptions on;
    on.description = "Plays the mod from the next start. Online, you meet only players of the same mod. Its saves "
                     "and downloadable content are kept apart from the game's own, in the folder ms0-patched.";
    if (image.empty()) {
        on.disabled = true;
        on.note = "Choose the mod first";
    }
    if (const char *forced = portablekit::env("PATCHED_DISC"); forced != nullptr) {
        on.disabled = true;
        on.note = "Set by D012_PATCHED_DISC";
    }
    if (ui::toggle_row("Play the modded disc", enabled, on)) {
        // Switched on: whether the next start can play it. The mod playing now can.
        const std::string found = enabled || image == playing ? std::string() : why_not_playable(image);
        if (!found.empty()) std::cout << "[disc mod] switched on, but: " << found << std::endl;
        {
            std::lock_guard guard(s.lock);
            s.enabled = !enabled;
            s.problem = found;
        }
        save_setting(kEnabledKey, enabled ? "0" : "1");
        return;  // the rows below follow from the next frame on
    }
    if (enabled && !problem.empty()) {
        ui::paragraph(problem, ui::colors::kDanger);
        ui::paragraph("To play it, choose the mod's patch (.xdelta) or disc image (.iso) again with Choose the mod… "
                      "above. Until then the game plays its own disc.",
                      ui::colors::kTextDim);
        return;  // a restart would not play it either
    }
    const bool wanted = enabled && !image.empty();
    if (wanted != !playing.empty() || (wanted && image != playing)) {
        ui::RowOptions restart;
        restart.description = "Closes the game and starts it again with the mod as chosen above. Progress since your "
                              "last save is lost.";
        if (ui::button_row("Restart the game now", restart)) {
            portablekit::install::request_restart_on_exit();
            // The game's next flip quits, and it flips once the menu is closed.
            ui::request_quit();
            ui::request_menu_close();
        }
    }
}
#endif

#if defined(D012_INSTALLER_BUILD) && !defined(PORTABLEKIT_ANDROID_APP)
// prepare_now() on a thread of its own; `tick` is told how far it is, a few
// times a second, and stops it by saying true.
std::optional<std::string> apply(const std::filesystem::path &file, std::filesystem::path &out,
                                 const std::function<bool(unsigned percent)> &tick) {
    portablekit::disc_patch::Progress progress;
    std::atomic<bool> finished{false};
    std::optional<std::string> error;
    std::string summary;
    std::thread worker([&] {
        try {
            error = prepare_now(file, progress, out, summary);
        } catch (const std::exception &e) {
            error = e.what();
        }
        finished = true;
    });
    unsigned told = 101u;
    while (!finished) {
        const std::uint64_t done = progress.done, total = progress.total;
        const unsigned percent = total != 0u ? static_cast<unsigned>(std::min<std::uint64_t>(done * 100u / total, 100u)) : 0u;
        if (percent != told && tick(told = percent)) progress.cancel = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    worker.join();
    return error;
}

void turn_on() {
    {
        State &s = state();
        std::lock_guard guard(s.lock);
        s.enabled = true;
    }
    save_setting(kEnabledKey, "1");
}
#endif

} // namespace

#if defined(D012_INSTALLER_BUILD) && !defined(PORTABLEKIT_ANDROID_APP)

void ask_at_setup() {
#if defined(PORTABLEKIT_HAS_RENDERER)
    ui::Layer &layer = ui::Layer::get();
    if (!layer.attached()) return;  // the setup in plain dialogs: the Disc mods page has it
    {
        State &s = state();
        std::lock_guard guard(s.lock);
        read_settings(s);
        if (!s.image.empty()) return;  // set up again: the mod chosen before stays
    }
    const auto back_pressed = [&layer] {
        const ImGuiKey cancel = layer.confirm_south() ? ImGuiKey_GamepadFaceRight : ImGuiKey_GamepadFaceDown;
        const bool back = layer.take_back();
        return ImGui::IsKeyPressed(cancel, false) || back;
    };
    constexpr const char *kSubtitle = "Setup";
    std::filesystem::path folder = ui::FileBrowser::home(), chosen;
    std::string error;
    for (;;) {
        bool browse = false, done = false, first = true;
        std::optional<std::filesystem::path> dropped;
        layer.run(
            [&] {
                dropped = layer.take_dropped_file();
                if (dropped || back_pressed()) return false;
                ui::begin_panel("##setup-disc-mod", "Play with a disc mod?", kSubtitle, false);
                ui::begin_content();
                ImGui::Dummy({0.0f, ImGui::GetFontSize() * 0.3f});
                ui::paragraph("If you don't know what this is, you can continue and add one later, on the menu's Disc "
                              "mods page.");
                ImGui::Dummy({0.0f, ImGui::GetFontSize() * 0.4f});
                ui::paragraph("A disc mod changes the game's disc, such as Emendatus. If you have one, choose its file: "
                              "a patch (.xdelta) or a disc image already patched (.iso).",
                              ui::colors::kTextDim);
                if (!error.empty()) ui::paragraph(error, ui::colors::kDanger);
                ImGui::Dummy({0.0f, ImGui::GetFontSize() * 0.6f});
                ui::RowOptions none;
                none.description = "Sets up the game as it is on your disc.";
                if (std::exchange(first, false)) ui::focus_next_row();
                if (ui::button_row("Continue without a mod", none)) done = true;
                ui::RowOptions choose_row;
                choose_row.description = "The mod is set up after the game, which adds a few minutes. It keeps its own "
                                         "saves.";
                if (ui::button_row("Choose a disc mod…", choose_row)) browse = true;
                ui::begin_footer();
                ui::hints({{ui::Control::Confirm, "Select"}, {ui::Control::Back, "Continue without a mod"}});
                ui::end_panel();
                return !done && !browse;
            },
            false);
        if (dropped) {
            chosen = *dropped;
        } else if (!browse || layer.window_closed()) {
            return;
        } else {
            ui::FileBrowser browser(folder, browser_options());
            chosen.clear();
            layer.run(
                [&] {
                    if (const auto file = layer.take_dropped_file()) {
                        chosen = *file;
                        return false;
                    }
                    const bool back = back_pressed();
                    ui::begin_panel("##setup-disc-mod-file", "Choose the mod", kSubtitle, false);
                    ui::begin_content();
                    const ui::FileBrowser::Result result = browser.frame(back);
                    layer.set_description("The mod's patch to the disc (.xdelta), or a disc image already patched "
                                          "(.iso).");
                    ui::begin_footer();
                    ui::hints({{ui::Control::Confirm, "Open"}, {ui::Control::Back, "Up a folder"}});
                    ui::end_panel();
                    if (result == ui::FileBrowser::Result::Chosen) chosen = browser.chosen();
                    return result == ui::FileBrowser::Result::Browsing;
                },
                false);
            if (layer.window_closed()) return;
            folder = browser.folder();
            if (chosen.empty()) continue;
        }
        error = problem_with(chosen);
        if (error.empty()) break;
    }
    save_setting(kSetupKey, portablekit::install::path_to_utf8(chosen));
    std::cout << "[disc mod] chosen in the setup: " << portablekit::install::path_to_utf8(chosen) << std::endl;
#endif
}

AfterSetup prepare_from_setup(portablekit::install::InstallerUi *given) {
    const auto dir = data_directory();
    auto entries = portablekit::install::read_settings_file(dir);
    const auto found = entries.find(kSetupKey);
    if (found == entries.end()) return AfterSetup::Play;
    const std::filesystem::path file = portablekit::install::path_from_utf8(found->second);
    entries.erase(found);
    portablekit::install::write_settings_file(dir, entries);
    if (file.empty()) return AfterSetup::Play;

    const std::string name = portablekit::install::path_to_utf8(file.filename());
    std::filesystem::path out;
    const compile_screens::Result result = compile_screens::run(
        given, "Setting up " + name,
        [&](portablekit::install::InstallerUi *, const compile_screens::Hooks &hooks) {
            const std::optional<std::string> error = apply(file, out, [&](unsigned percent) {
                hooks.listener(name, percent);
                return hooks.stop();
            });
            if (error) hooks.listener(*error, 100u);
            return error ? 1 : 0;
        },
        "Applying the mod to your copy of the disc", "Cancelling leaves the mod out. The game is ready to play.");
    if (result.outcome == compile_screens::Outcome::Done) {
        choose(out);
        turn_on();
        return AfterSetup::Play;  // its code is compiled as at any start (mod_code::prepare)
    }
    if (result.outcome == compile_screens::Outcome::Cancelled) return AfterSetup::Play;
    const bool play = portablekit::install::report_warning(
        "The mod was not set up", name + ": " + result.message +
                                      "\n\nThe game can be played without it. You can choose a mod again on the menu's "
                                      "Disc mods page.");
    return play ? AfterSetup::Play : AfterSetup::Quit;
}

int prepare_from_command_line(const std::filesystem::path &file) {
    // The Windows setup reads these lines, and shows the last one when this fails.
    const auto say = [](unsigned percent, const std::string &message) {
        std::cout << "[compile-game] " << percent << "% " << message << std::endl;
    };
    std::error_code ec;
    std::string problem;
    if (!std::filesystem::is_regular_file(file, ec))
        problem = portablekit::install::path_to_utf8(file) + " is not there.";
    else
        problem = problem_with(file);
    constexpr unsigned kApplyShare = 20u;  // of 100
    std::filesystem::path out;
    if (problem.empty())
        problem = apply(file, out, [&](unsigned percent) {
                      say(percent * kApplyShare / 100u, "Applying the mod to your copy of the disc");
                      return false;
                  }).value_or(std::string());
    if (!problem.empty()) {
        std::cout << problem << std::endl;
        return 1;
    }
    choose(out);
    turn_on();
    std::string why;
    const mod_code::Outcome outcome = mod_code::compile(
        out,
        [&](const std::string &message, unsigned percent) {
            say(kApplyShare + percent * (100u - kApplyShare) / 100u, message);
        },
        {}, why);
    // The mod is ready all the same: its first start compiles what is missing.
    if (outcome != mod_code::Outcome::Done) std::cout << "[disc mod] the mod's code is not compiled: " << why << std::endl;
    return 0;
}

#endif

std::filesystem::path disc_for_this_start() {
    State &s = state();
    std::lock_guard guard(s.lock);
    read_settings(s);
    std::error_code ec;
    s.playing = s.enabled && std::filesystem::is_regular_file(s.image, ec) ? s.image : std::filesystem::path();
    return s.playing;
}

std::string playing_name() {
    if (!portablekit::patched::active()) return {};
    State &s = state();
    std::lock_guard guard(s.lock);
    return s.playing.empty() ? std::string() : mod_name(s.playing);
}

// Once the game's disc is open: a mod that is switched on and does not play
// is not what the page names as playing, and the page says why.
static void note_mod_left_out() {
    if (portablekit::patched::active() || portablekit::env("PATCHED_DISC") != nullptr ||
        portablekit::env("NO_PATCHED_DISC") != nullptr)
        return;
    State &s = state();
    std::lock_guard guard(s.lock);
    read_settings(s);
    s.playing.clear();
    if (!s.enabled || s.image.empty()) return;
    s.problem = why_not_playable(s.image);
    if (!s.problem.empty())
        std::cout << "[disc mod] switched on, but the game's own disc plays: " << s.problem << std::endl;
}

void install(portablekit::HleRegistrar &) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    note_mod_left_out();
    // Test only: prepares a patch as the game starts.
    if (const char *patch = portablekit::env("TEST_DISC_PATCH"); patch != nullptr && *patch != '\0') {
        portablekit::disc_patch::Progress progress;
        std::filesystem::path out;
        std::string summary;
        const auto error = prepare_now(portablekit::install::path_from_utf8(patch), progress, out, summary);
        std::cout << "[disc mod] test preparation: " << (error ? *error : summary + " " +
                                                                              portablekit::install::path_to_utf8(out))
                  << std::endl;
    }
    if (portablekit::patched::active())
        std::cout << "[disc mod] online with the tag " << portablekit::adhoc_version_tag()
                  << ": only copies playing the same mod meet this one" << std::endl;
#if defined(PORTABLEKIT_HAS_RENDERER)
    portablekit::ui::add_settings_page("Disc mods", &page_rows);
#endif
}

} // namespace d012::disc_mod
