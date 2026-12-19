// Two looks the Labyrinth's board lacks (docs/port/labyrinth-view.md):
//
//   - the map's room cursor: on the map opened during a run (Select), the
//     D-pad puts the game's own cursor box on the room the player is in and
//     moves it between the rooms found so far, the view following it; the
//     room's Cloister and floor ("Cloister of Beginnings 2F") replace the
//     legend while it is out. Circle puts it away and brings the legend
//     back; Circle again, or Select, closes the map as before. L and R still
//     scroll a page;
//   - the held Job Cards: Square on the board moves the card cursor to the
//     Job Cards held right of the hand, and the board's info panel shows the
//     card under it, as it does a Job Card in the hand; left and right pick
//     another, Square or Circle goes back to the hand.
//
// Both have a prompt in the top bar, beside the game's own: "Job Cards" with
// Square on the board, "Check rooms" with the D-pad's four arrows on the map.
//
// How (menu overlay, the Labyrinth: "Colosseum" inside the game):
//
//   - the board's state 7 calls the map's frame (0x08A0689C, start -1) every
//     frame while the hand waits for a card, whether the map is open or not:
//     with the map closed (kind 3) it opens it on Select or returns 0, and the
//     board goes on to read Cross/Circle/Triangle; with it open (kind 2) it
//     closes it on Cross, Circle or Select, steps its view (0x08A0861C) by the
//     D-pad and L/R, and returns 1, and the board reads nothing more. So that
//     call is where Square is taken (returning 1 while the Job Cards are
//     looked at: the hand and its cursor wait) and where the D-pad moves the
//     map's cursor, the game's frame run with the D-pad taken away so that L
//     and R still scroll;
//   - the overrides are the map's frame and state 7 (0x08A02358, each frame
//     on the board), which the game calls through its function table. Calls
//     inside one recompiled unit are plain jumps that no override sees, which
//     rules out the view step and the state dispatcher (0x089EEFDC);
//   - the start-point map (the same code, kind 1) has a cursor box: mark 1
//     among the map's marks. The map of a run has none, so one is added to
//     its marks and moved as 0x089FE33C moves it, and the map's refresh
//     (0x089FE180) draws it. The name is the start points' (0x089FBB90:
//     message 0x60, the floor's name and number), on the legend's plate (map
//     part 17) with its texts and icons (parts 18 to 25) hidden. A room on the
//     map is a floor; the rooms drawn (faded until visited) are the ones with
//     flag 1, which is all of them but the hidden ones;
//   - the info panel shows the record at work +0x3158 (0x08A00C38): a Job
//     Card in the hand is kind 3 with the card's id at +1, and a held card is
//     shown the same way. Back on the hand, 0x089F43D8 puts the hand's card
//     back and 0x089F30E8 the cursor (part 0x1F, posed on a frame of the hand
//     model); on a held card the cursor is posed on the held cards' model
//     (part 0xE6) as the count marks are (0x089F70F0);
//   - the prompts are texts of the port's own, as the game's top bar text
//     (text 0 on part 0) is drawn and just left of it.
//
// D012_NO_LABYRINTH_VIEW=1 turns both off; D012_TRACE_LABYRINTH_VIEW=1 logs
// what they do.
//
// MIT licence; see port/README.md.

#include "d012_decomp_harness.hpp"
#include "d012_labyrinth_view_rules.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <string>
#include <vector>

namespace d012::labyrinth_view {
namespace {

namespace rules = d012::labyrinth_view_rules;

// ---- The game ----------------------------------------------------------------

// menu overlay: the Labyrinth
constexpr std::uint32_t kSingleton = 0x08A0B6A0u;  // its object; +0x14C the work block
constexpr std::uint32_t kWork = 0x14Cu, kWorkSize = 0x33C90u;
constexpr std::uint32_t kBoardStep = 0x08A02358u;   // (object): state 7, the board, each frame
constexpr std::uint32_t kMapFrame = 0x08A0689Cu;    // (object, start point or -1): 0 the map closed, else 1
constexpr std::uint32_t kFromHand = 0x08A037BCu;    // its return in state 7, the hand waiting
constexpr std::uint32_t kMapRefresh = 0x089FE180u;  // (object): the map's rooms and marks placed for the view
constexpr std::uint32_t kMoveMark = 0x089FD1F0u;    // (object, mark, x, y in pixels)
constexpr std::uint32_t kFloorName = 0x089FBB90u;   // (object, floor, 1): "<name> <n>F"
constexpr std::uint32_t kShowHandCard = 0x089F43D8u;    // (object): the hand's card to the panel
constexpr std::uint32_t kPoseHandCursor = 0x089F30E8u;  // (object): the cursor on the hand's card
// main
constexpr std::uint32_t kSound = 0x088D4BF4u;  // (sound): 0 a move, 1 a choice, 2 back
constexpr std::uint32_t kHelpLine = 0x0888550Cu;  // (help line, messages, 0, message)
constexpr std::uint32_t kHelp = 0x089D69E8u;      // -> the help line
constexpr std::uint32_t kTextFromString = 0x0887D868u;  // (font, 0, utf16, -1, 0, 0, 0, 0)
constexpr std::uint32_t kTextSetUp = 0x0887BA04u, kTextCopy = 0x0887E534u, kTextFree = 0x0887BA5Cu;
constexpr std::uint32_t kTextAttach = 0x088D40BCu;  // (parts, texts, text, flags, part, locator)
constexpr std::uint32_t kPartShow = 0x088D9CD8u, kPartHide = 0x088D9CFCu;
constexpr std::uint32_t kLocator = 0x088DA0A8u;     // (part, frame, &matrix 0x40, &colour)
constexpr std::uint32_t kPartMatrix = 0x088D9B84u;  // (part, &matrix)
constexpr std::uint32_t kPartColour = 0x088D9AF4u;  // (part, &colour)
constexpr std::uint32_t kFont = 0x089D6998u;        // -> the text font
// The first logical pad (docs/research/pad-module.md on the decompile
// branch): +8 the buttons pressed this frame, +0x18 those repeating (a press
// first, then every few frames while held); the low words.
constexpr std::uint32_t kPad = 0x08C15C50u, kPressed = 0x08u, kRepeat = 0x18u;
constexpr std::uint32_t kConfirm = 0x4u, kCancel = 0x8u, kSquare = 0x8000u, kTriangle = 0x1000u, kSelect = 0x80000u;
constexpr std::uint32_t kUp = 0x10u, kDown = 0x20u, kLeft = 0x40u, kRight = 0x80u;
constexpr std::uint32_t kStickUp = 0x100u, kStickDown = 0x200u, kStickLeft = 0x400u, kStickRight = 0x800u;

// The work block
constexpr std::uint32_t kState = 0x3278u, kStateBoard = 7u;
constexpr std::uint32_t kParts = 0x488u, kTexts = 0xA8Cu, kMessages = 0xA88u;  // parts and texts by id
constexpr std::uint32_t kCardHeader = 0x40u, kCardRows = 0x44u;  // the Job Cards' table: count at header +0x10
constexpr std::uint32_t kCardRowSize = 0x20u, kCardEffect = 0xEu;  // a row: +0xA name, +0xC text, +0xE effect line
constexpr std::uint32_t kHeld = 0x2E70u;          // three slots of 4 bytes: the card (s8, -1 none)
// The info panel: the record it is to show next (+0x30D4) and the frames until
// it does (+0x30D0, s8; menu 0x08A00D98 counts it down and then copies the
// record to +0x3158 and draws it, in the mode at +0x30D1).
constexpr std::uint32_t kPanelCountdown = 0x30D0u, kPanelMode = 0x30D1u;
constexpr std::uint32_t kPanelNext = 0x30D4u, kPanelRecordSize = 0x84u;
constexpr std::uint8_t kKindJobCard = 3u;
constexpr std::uint32_t kPlayerFloor = 0x2724u + 0x0Au;  // the board block's floor (u16)
// Parts of the board
constexpr std::uint32_t kTopBarPart = 0u, kTopBarText = 0u;
constexpr std::uint32_t kCardCursor = 0x1Fu, kHeldModel = 0xE6u;
constexpr std::array<std::uint32_t, 3> kHeldFrame{2u, 1u, 0u};  // the held cards' frames on their model
// The map block (work block +0x38A0)
constexpr std::uint32_t kMap = 0x38A0u;
// The kind: 0 none, 1 the start points', 2 a run's map open, 3 a run's map
// closed (Select opens it). Flag 2: closing.
constexpr std::uint32_t kMapKind = 0x0u, kMapFlags = 0x4u, kMapParts = 0xCu;
constexpr std::uint32_t kMapOfRun = 2u, kMapClosed = 3u, kMapClosing = 0x2u;
constexpr std::uint32_t kViewLeft = 0x112u, kViewTop = 0x114u, kViewMostLeft = 0x116u, kViewMostTop = 0x118u;
constexpr int kViewWidth = 40, kViewHeight = 12, kRoomWidth = 4, kRoomHeight = 1, kCell = 11;
constexpr std::uint32_t kMarks = 0x1544u, kMarkCount = 0x26D64u, kMarkSize = 8u;  // id, lit, x, y, room
constexpr std::uint32_t kMarkCapacity = (kMarkCount - kMarks) / kMarkSize;
constexpr std::uint32_t kRooms = 0x26D6Cu, kRoomCount = 0x2D16Cu, kRoomSize = 8u;  // flags, -, floor, x, y
constexpr std::uint32_t kRoomCapacity = 0xC80u;
constexpr std::int8_t kCursorMark = 1;
constexpr std::uint32_t kLegendPlate = 17u, kLegendIconFirst = 18u, kLegendIconLast = 25u;
constexpr std::uint32_t kLegendTextFirst = 130u, kLegendTextLast = 145u, kLegendShadowFirst = 138u;
// The texts' fields: +0 the glyphs (+0xE their width at scale 1), +8 and +0xC
// the colours, +0x10 the flags (0x400 shown), +0x14 x, +0x16 y, +0x18 and
// +0x1C the scale. On a part's list: +0x4C the next, +0x54 the one before;
// the part: +0x30 the first, +0x34 the last, +0x38 how many.
constexpr std::uint32_t kTextShown = 0x400u;
// Below the EBOOT: the port's texts (an array as the game's) and their string.
constexpr std::uint32_t kOurTexts = 0x08803A00u;  // [0] the prompt, [1] the room's name, [2] its shadow
constexpr std::uint32_t kPromptId = 0u, kNameId = 1u, kShadowId = 2u;
constexpr std::uint32_t kString = 0x08803A40u, kStringRoom = 0x80u;
// The attach flags: across 1 left, 2 middle, 4 right; down 8 top, 0x10
// middle, 0x20 bottom.
constexpr std::uint32_t kRightMiddle = 0x14u, kMiddleMiddle = 0x12u;
// Where the room's name goes on the legend's plate (PSP pixels).
constexpr int kNameX = 240, kNameY = 241;
constexpr float kNameScale = 0.6f;

// ---- State -------------------------------------------------------------------

enum class Prompt { None, JobCards, Rooms };

struct State {
    bool enabled = false;
    bool trace = false;
    std::uint64_t frame = 0;
    std::uint32_t work = 0;
    // Frames the hand waited with the map closed (hand) and open (map).
    std::uint64_t hand_seen = 0, map_seen = 0;
    // The prompt: its text and what it says.
    std::uint32_t prompt = 0;
    Prompt says = Prompt::None;
    // The held Job Cards looked at, on which slot.
    bool cards = false;
    int slot = 0;
    // The map's cursor, on which room; its name's texts and the part they are on.
    bool cursor = false;
    int room = -1;
    std::uint32_t name = 0, shadow = 0, plate = 0;
    bool legend_hidden = false;
};

State &state() {
    static State s;
    return s;
}

bool flag(const char *name) {
    const char *value = std::getenv(name);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

bool in_ram(Guest *g, std::uint32_t address, std::uint32_t length) {
    const std::uint32_t offset = (address & 0x1FFFFFFFu) - GUEST_RAM_BASE;
    return address != 0u && offset < g->ram_size && g->ram_size - offset >= length;
}

GuestRegs arguments_of(const decomp::CallState &in) {
    GuestRegs regs{};
    for (int i = 0; i < 8; ++i) regs.a[i] = in.gpr[4 + i];
    for (int i = 0; i < 4; ++i) regs.f[i] = in.fpr[12 + i];
    return regs;
}

float ldf(Guest *g, std::uint32_t a) {
    float v;
    std::memcpy(&v, g_ptr(g, a, 4u), 4u);
    return v;
}

std::uint16_t ld16(Guest *g, std::uint32_t a) { return static_cast<std::uint16_t>(g_ld16s(g, a)); }

// The work block while the Labyrinth's object has one; 0 otherwise.
std::uint32_t work(Guest *g) {
    const std::uint32_t object = g_ld32(g, kSingleton);
    if (!in_ram(g, object, kWork + 4u)) return 0u;
    const std::uint32_t w = g_ld32(g, object + kWork);
    return in_ram(g, w, kWorkSize) ? w : 0u;
}

std::uint32_t pad(Guest *g, std::uint32_t field) { return g_ld32(g, kPad + field); }

void sound(Guest *g, std::uint32_t which) { g_call1(g, kSound, which); }

// The original of `address` run as if the buttons in `mask` were not down:
// cleared from the pad's held, pressed, released and repeating words, and
// put back after (so the next frame sees no new press).
std::uint32_t call_without(Guest *g, std::uint32_t address, const decomp::CallState &in, std::uint32_t mask) {
    std::array<std::uint32_t, 4> kept{};
    for (std::uint32_t i = 0; i < 4u; ++i) {
        kept[i] = g_ld32(g, kPad + 8u * i);
        g_st32(g, kPad + 8u * i, kept[i] & ~mask);
    }
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, address, regs);
    for (std::uint32_t i = 0; i < 4u; ++i) g_st32(g, kPad + 8u * i, kept[i]);
    return regs.v0;
}

void log(const std::string &what) {
    if (state().trace) std::cout << "[labyrinth-view] " << what << std::endl;
}

// ---- Texts -------------------------------------------------------------------

constexpr std::uint16_t kGlyph = 0x001Eu;  // then the glyph's code << 8 | 1
// Square, and the D-pad with its up, down, left and right arm lit.
constexpr std::uint16_t kSquareGlyph = 0x3001u;
constexpr std::uint16_t kDpadUp = 0x2801u, kDpadDown = 0x2901u, kDpadLeft = 0x2A01u, kDpadRight = 0x2B01u;

std::uint32_t text_from(Guest *g, const std::vector<std::uint16_t> &units) {
    const std::size_t n = std::min<std::size_t>(units.size(), kStringRoom / 2u - 1u);
    for (std::size_t i = 0; i < n; ++i) g_st16(g, kString + 2u * static_cast<std::uint32_t>(i), units[i]);
    g_st16(g, kString + 2u * static_cast<std::uint32_t>(n), 0u);
    const std::uint32_t text = g_call8(g, kTextFromString, g_ld32(g, kFont), 0u, kString, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
    if (text != 0u) g_call1(g, kTextSetUp, text);
    return text;
}

std::vector<std::uint16_t> units_of(std::initializer_list<std::uint16_t> glyphs, const char *words) {
    std::vector<std::uint16_t> units;
    for (const std::uint16_t glyph : glyphs) {
        units.push_back(kGlyph);
        units.push_back(glyph);
    }
    for (const char *c = words; *c != '\0'; ++c) units.push_back(static_cast<std::uint8_t>(*c));
    return units;
}

void set_shown(Guest *g, std::uint32_t text, bool shown) {
    if (text == 0u) return;
    const std::uint32_t flags = g_ld32(g, text + 0x10u);
    g_st32(g, text + 0x10u, shown ? flags | kTextShown : flags & ~kTextShown);
}

bool shown(Guest *g, std::uint32_t text) { return text != 0u && (g_ld32(g, text + 0x10u) & kTextShown) != 0u; }

// The width of a text as drawn. Its glyphs (+0) keep the width at scale 1
// (+0xE) and the runs it is drawn in (+0x1C the first; a run: +0 its width, +0xC
// flags 0x1800 for one of button icons, +0x10 the next). Letters are drawn at the
// text's scale (+0x18), but icons fill their cells at scale 1, so a prompt with
// icons is wider than the width times the scale (the board's "Map" and
// "Customization": 147 pixels, where 240 x 0.5 is 120).
float width(Guest *g, std::uint32_t text) {
    const std::uint32_t glyphs = g_ld32(g, text);
    if (!in_ram(g, glyphs, 0x40u)) return 0.0f;
    const float scale = ldf(g, text + 0x18u);
    float drawn = 0.0f;
    std::uint32_t total = 0u, n = 0u;
    for (std::uint32_t run = g_ld32(g, glyphs + 0x1Cu); in_ram(g, run, 0x18u) && n < 64u; run = g_ld32(g, run + 0x10u), ++n) {
        const std::uint32_t w = g_ld32(g, run);
        total += w;
        drawn += static_cast<float>(w) * ((g_ld32(g, run + 0xCu) & 0x1800u) == 0x1800u ? 1.0f : scale);
    }
    // Runs that do not add up to the width: the width as it says.
    if (n == 0u || total != ld16(g, glyphs + 0xEu)) return static_cast<float>(ld16(g, glyphs + 0xEu)) * scale;
    return drawn;
}

void place(Guest *g, std::uint32_t text, int x, int y) {
    g_st16(g, text + 0x14u, static_cast<std::uint16_t>(x));
    g_st16(g, text + 0x16u, static_cast<std::uint16_t>(y));
}

// Whether `text` is on `part`'s list of texts.
bool listed(Guest *g, std::uint32_t part, std::uint32_t text) {
    if (part == 0u) return false;
    std::uint32_t n = 0u;
    for (std::uint32_t t = g_ld32(g, part + 0x30u); t != 0u && n < 256u; t = g_ld32(g, t + 0x4Cu), ++n)
        if (t == text) return true;
    return false;
}

// On `parts`' part `id`, as the game attaches its texts.
void attach(Guest *g, std::uint32_t parts, std::uint32_t id, std::uint32_t our_id, std::uint32_t text,
            std::uint32_t align) {
    g_st32(g, kOurTexts + 4u * our_id, text);
    g_call8(g, kTextAttach, parts, kOurTexts, our_id, align, id, 0u, 0u, 0u);
}

// Off `part`'s list, if it is on it, and released.
void release(Guest *g, std::uint32_t part, std::uint32_t text) {
    if (text == 0u) return;
    if (listed(g, part, text)) {
        const std::uint32_t next = g_ld32(g, text + 0x4Cu), before = g_ld32(g, text + 0x54u);
        if (before != 0u) g_st32(g, before + 0x4Cu, next);
        else g_st32(g, part + 0x30u, next);
        if (next != 0u) g_st32(g, next + 0x54u, before);
        else g_st32(g, part + 0x34u, before);
        const std::uint32_t count = g_ld32(g, part + 0x38u);
        if (count != 0u) g_st32(g, part + 0x38u, count - 1u);
        g_st32(g, text + 0x4Cu, 0u);
        g_st32(g, text + 0x54u, 0u);
    }
    g_call1(g, kTextFree, text);
}

// Colours and scale as `like`'s (and its flags, when `flags`).
void dress_as(Guest *g, std::uint32_t text, std::uint32_t like, bool flags) {
    for (std::uint32_t o = 0x08u; o < 0x10u; o += 4u) g_st32(g, text + o, g_ld32(g, like + o));
    if (flags) g_st32(g, text + 0x10u, g_ld32(g, like + 0x10u));
    for (std::uint32_t o = 0x18u; o < 0x28u; o += 4u) g_st32(g, text + o, g_ld32(g, like + o));
}

// ---- The prompt in the top bar -------------------------------------------------

std::uint32_t top_bar(Guest *g, std::uint32_t w) { return g_ld32(g, w + kParts + 4u * kTopBarPart); }

void drop_prompt(Guest *g, std::uint32_t w) {
    State &s = state();
    if (s.prompt != 0u) release(g, w != 0u ? top_bar(g, w) : 0u, s.prompt);
    g_st32(g, kOurTexts + 4u * kPromptId, 0u);
    s.prompt = 0u;
    s.says = Prompt::None;
}

void show_prompt(Guest *g, std::uint32_t w, Prompt says) {
    State &s = state();
    const std::uint32_t part = top_bar(g, w), game = g_ld32(g, w + kTexts + 4u * kTopBarText);
    if (part == 0u || game == 0u) {
        set_shown(g, s.prompt, false);
        return;
    }
    if (s.says != says) {
        drop_prompt(g, w);
        // Two spaces after, as the game's own prompts have before the next.
        s.prompt = says == Prompt::JobCards ? text_from(g, units_of({kSquareGlyph}, "Job Cards  "))
                                            : text_from(g, units_of({kDpadUp, kDpadDown, kDpadLeft, kDpadRight}, "Check rooms  "));
        if (s.prompt == 0u) return;
        s.says = says;
        attach(g, w + kParts, kTopBarPart, kPromptId, s.prompt, kRightMiddle);
        log(std::string("prompt: ") + (says == Prompt::JobCards ? "Job Cards" : "Check rooms"));
    }
    if (!listed(g, part, s.prompt)) attach(g, w + kParts, kTopBarPart, kPromptId, s.prompt, kRightMiddle);
    // As the game's own, just left of it.
    dress_as(g, s.prompt, game, true);
    place(g, s.prompt, g_ld16s(g, game + 0x14u) - static_cast<int>(width(g, game) + 0.5f), g_ld16s(g, game + 0x16u));
    set_shown(g, s.prompt, shown(g, game));
}

// ---- The held Job Cards --------------------------------------------------------

std::array<int, 3> held(Guest *g, std::uint32_t w) {
    std::array<int, 3> slots{};
    for (std::uint32_t i = 0; i < 3u; ++i) slots[i] = g_ld8s(g, w + kHeld + 4u * i);
    return slots;
}

void cursor_on_slot(Guest *g, std::uint32_t w, int slot) {
    const std::uint32_t model = g_ld32(g, w + kParts + 4u * kHeldModel);
    const std::uint32_t cursor = g_ld32(g, w + kParts + 4u * kCardCursor);
    if (model == 0u || cursor == 0u) return;
    const std::uint32_t buffer = g_push(g, 0x50u), matrix = buffer, colour = buffer + 0x40u;
    g_call4(g, kLocator, model, kHeldFrame[static_cast<std::size_t>(slot)], matrix, colour);
    g_call2(g, kPartMatrix, cursor, matrix);
    g_call2(g, kPartColour, cursor, colour);
    g_pop(g, 0x50u);
}

void show_card(Guest *g, std::uint32_t w, int slot) {
    const int card = held(g, w)[static_cast<std::size_t>(slot)];
    if (card < 0) return;
    // As the panel shows a Job Card in the hand (0x089F43D8): kind 3, the card
    // at +1, drawn next frame.
    for (std::uint32_t o = 0; o < kPanelRecordSize; o += 4u) g_st32(g, w + kPanelNext + o, 0u);
    g_st8(g, w + kPanelNext, kKindJobCard);
    g_st8(g, w + kPanelNext + 1u, static_cast<std::uint8_t>(card));
    g_st8(g, w + kPanelMode, 0u);
    g_st8(g, w + kPanelCountdown, 1u);
    cursor_on_slot(g, w, slot);
    // The help line: the card's effect in a line ("Card Luck will not decrease!").
    const std::uint32_t header = g_ld32(g, w + kCardHeader), rows = g_ld32(g, w + kCardRows);
    if (in_ram(g, header, 0x14u) && in_ram(g, rows, kCardRowSize) && card < g_ld16s(g, header + 0x10u)) {
        const std::uint16_t effect = ld16(g, rows + kCardRowSize * static_cast<std::uint32_t>(card) + kCardEffect);
        const std::uint32_t help = g_ld32(g, kHelp);
        if (effect != 0xFFFFu && help != 0u) g_call4(g, kHelpLine, help, g_ld32(g, w + kMessages), 0u, effect);
    }
    log("Job Card " + std::to_string(card) + " in slot " + std::to_string(slot));
}

bool open_cards(Guest *g, std::uint32_t w) {
    State &s = state();
    const int slot = rules::first_card(held(g, w));
    if (slot < 0) return false;
    s.cards = true;
    s.slot = slot;
    sound(g, 1u);
    show_card(g, w, slot);
    return true;
}

void close_cards(Guest *g, std::uint32_t self, bool with_sound) {
    State &s = state();
    if (!s.cards) return;
    s.cards = false;
    if (with_sound) sound(g, 2u);
    g_call1(g, kShowHandCard, self);
    g_call1(g, kPoseHandCursor, self);
    log("back to the hand");
}

// A frame of the hand waiting while the cards are looked at.
void cards_frame(Guest *g, std::uint32_t self, std::uint32_t w) {
    State &s = state();
    const std::uint32_t pressed = pad(g, kPressed), repeat = pad(g, kRepeat);
    if ((pressed & (kSquare | kCancel)) != 0u) {
        close_cards(g, self, true);
        return;
    }
    const std::array<int, 3> slots = held(g, w);
    if (slots[static_cast<std::size_t>(s.slot)] < 0) {  // not ours to keep
        close_cards(g, self, false);
        return;
    }
    const int dir = (repeat & (kLeft | kStickLeft)) != 0u ? -1 : (repeat & (kRight | kStickRight)) != 0u ? 1 : 0;
    if (dir != 0) {
        const int next = rules::next_card(slots, s.slot, dir);
        if (next != s.slot) {
            s.slot = next;
            sound(g, 0u);
            show_card(g, w, next);
        }
    }
    cursor_on_slot(g, w, s.slot);
}

// ---- The map's cursor ------------------------------------------------------------

std::uint32_t map(std::uint32_t w) { return w + kMap; }

std::vector<rules::Room> rooms_of(Guest *g, std::uint32_t w, std::vector<int> *floors) {
    std::vector<rules::Room> rooms;
    const std::uint32_t m = map(w);
    const std::uint32_t count = std::min<std::uint32_t>(g_ld32(g, m + kRoomCount), kRoomCapacity);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t r = m + kRooms + kRoomSize * i;
        rooms.push_back({g_ld16s(g, r + 4u), g_ld16s(g, r + 6u), (g_ld8(g, r) & 1u) != 0u});
        if (floors != nullptr) floors->push_back(ld16(g, r + 2u));
    }
    return rooms;
}

int cursor_mark(Guest *g, std::uint32_t w) {
    const std::uint32_t m = map(w);
    const std::uint32_t count = std::min(g_ld32(g, m + kMarkCount), kMarkCapacity);
    for (std::uint32_t i = 0; i < count; ++i)
        if (g_ld8s(g, m + kMarks + kMarkSize * i) == kCursorMark) return static_cast<int>(i);
    return -1;
}

void add_cursor_mark(Guest *g, std::uint32_t w) {
    if (cursor_mark(g, w) >= 0) return;
    const std::uint32_t m = map(w), count = g_ld32(g, m + kMarkCount);
    if (count >= kMarkCapacity) return;
    const std::uint32_t at = m + kMarks + kMarkSize * count;
    g_st8(g, at, static_cast<std::uint8_t>(kCursorMark));
    g_st8(g, at + 1u, 0u);
    g_st16(g, at + 2u, 0u);
    g_st16(g, at + 4u, 0u);
    g_st16(g, at + 6u, 0xFFFFu);
    g_st32(g, m + kMarkCount, count + 1u);
}

void remove_cursor_mark(Guest *g, std::uint32_t w) {
    const int i = cursor_mark(g, w);
    if (i < 0) return;
    const std::uint32_t m = map(w), last = g_ld32(g, m + kMarkCount) - 1u;
    const std::uint32_t at = m + kMarks + kMarkSize * static_cast<std::uint32_t>(i), end = m + kMarks + kMarkSize * last;
    g_st32(g, at, g_ld32(g, end));
    g_st32(g, at + 4u, g_ld32(g, end + 4u));
    g_st32(g, m + kMarkCount, last);
}

std::uint32_t map_part(Guest *g, std::uint32_t w, std::uint32_t id) { return g_ld32(g, map(w) + kMapParts + 4u * id); }

void show_legend(Guest *g, std::uint32_t w, bool show) {
    for (std::uint32_t id = kLegendTextFirst; id <= kLegendTextLast; ++id)
        set_shown(g, g_ld32(g, w + kTexts + 4u * id), show);
    for (std::uint32_t id = kLegendIconFirst; id <= kLegendIconLast; ++id) {
        const std::uint32_t part = map_part(g, w, id);
        if (part != 0u) g_call1(g, show ? kPartShow : kPartHide, part);
    }
    state().legend_hidden = !show;
}

void drop_name(Guest *g) {
    State &s = state();
    release(g, s.plate, s.shadow);
    release(g, s.plate, s.name);
    g_st32(g, kOurTexts + 4u * kNameId, 0u);
    g_st32(g, kOurTexts + 4u * kShadowId, 0u);
    s.name = s.shadow = s.plate = 0u;
}

void show_name(Guest *g, std::uint32_t self, std::uint32_t w, int floor) {
    State &s = state();
    drop_name(g);
    const std::uint32_t plate = map_part(g, w, kLegendPlate);
    if (plate == 0u) return;
    const std::uint32_t name = g_call3(g, kFloorName, self, static_cast<std::uint32_t>(floor), 1u);
    if (name == 0u) return;
    const std::uint32_t shadow = g_call1(g, kTextCopy, name);
    s.plate = plate;
    s.name = name;
    s.shadow = shadow;
    // As the legend's texts: a shadow a pixel down and right, then the text.
    const std::uint32_t parts = map(w) + kMapParts;
    if (shadow != 0u) attach(g, parts, kLegendPlate, kShadowId, shadow, kMiddleMiddle);
    attach(g, parts, kLegendPlate, kNameId, name, kMiddleMiddle);
    const std::uint32_t like = g_ld32(g, w + kTexts + 4u * kLegendTextFirst);
    const std::uint32_t like_shadow = g_ld32(g, w + kTexts + 4u * kLegendShadowFirst);
    for (const std::uint32_t t : {name, shadow}) {
        if (t == 0u) continue;
        if (like != 0u) dress_as(g, t, t == shadow && like_shadow != 0u ? like_shadow : like, false);
        g_stf(g, t + 0x18u, kNameScale);
        g_stf(g, t + 0x1Cu, kNameScale);
        set_shown(g, t, true);
    }
    if (shadow != 0u) place(g, shadow, kNameX + 1, kNameY + 1);
    place(g, name, kNameX, kNameY);
    if (s.trace)
        std::cout << "[labyrinth-view] name of floor " << floor << ": flags " << std::hex << g_ld32(g, name + 0x10u)
                  << std::dec << ", width " << width(g, name) << std::endl;
}

// The cursor on room `room`: the view moved to show it, the mark on it, its name.
void cursor_to(Guest *g, std::uint32_t self, std::uint32_t w, int room) {
    State &s = state();
    std::vector<int> floors;
    const std::vector<rules::Room> rooms = rooms_of(g, w, &floors);
    if (room < 0 || room >= static_cast<int>(rooms.size())) return;
    s.room = room;
    const rules::Room &r = rooms[static_cast<std::size_t>(room)];
    const std::uint32_t m = map(w);
    g_st16(g, m + kViewLeft,
           static_cast<std::uint16_t>(rules::follow(g_ld16s(g, m + kViewLeft), r.x, kRoomWidth, kViewWidth,
                                                    g_ld16s(g, m + kViewMostLeft))));
    g_st16(g, m + kViewTop,
           static_cast<std::uint16_t>(rules::follow(g_ld16s(g, m + kViewTop), r.y, kRoomHeight, kViewHeight,
                                                    g_ld16s(g, m + kViewMostTop))));
    add_cursor_mark(g, w);
    g_call4(g, kMoveMark, self, static_cast<std::uint32_t>(kCursorMark), static_cast<std::uint32_t>(r.x * kCell),
            static_cast<std::uint32_t>(r.y * kCell));
    g_call1(g, kMapRefresh, self);
    show_name(g, self, w, floors[static_cast<std::size_t>(room)]);
    show_legend(g, w, false);
    log("room " + std::to_string(room) + " at " + std::to_string(r.x) + "," + std::to_string(r.y) + ", floor " +
        std::to_string(floors[static_cast<std::size_t>(room)]));
}

void open_cursor(Guest *g, std::uint32_t self, std::uint32_t w) {
    State &s = state();
    std::vector<int> floors;
    const std::vector<rules::Room> rooms = rooms_of(g, w, &floors);
    const int room = rules::start(rooms, floors, ld16(g, w + kPlayerFloor));
    if (room < 0) return;
    s.cursor = true;
    sound(g, 0u);
    cursor_to(g, self, w, room);
}

// The cursor put away: the mark off the map, the name off the plate, the
// legend back. `map_open`: the map is still there to be drawn again.
void close_cursor(Guest *g, std::uint32_t self, std::uint32_t w, bool map_open, bool with_sound) {
    State &s = state();
    if (!s.cursor) return;
    s.cursor = false;
    s.room = -1;
    drop_name(g);
    if (w != 0u) {
        remove_cursor_mark(g, w);
        if (s.legend_hidden) show_legend(g, w, true);
        if (map_open || g_ld32(g, map(w) + kMapKind) == kMapOfRun) g_call1(g, kMapRefresh, self);
    }
    s.legend_hidden = false;
    if (with_sound) sound(g, 2u);
    log("cursor put away");
}

// ---- Overrides -------------------------------------------------------------------

// A frame of a run's map with the hand waiting: the D-pad moves the cursor
// (and brings it out). Returns the buttons the map's own frame is not to see:
// the D-pad always, so that its view step (0x08A0861C, which the D-pad and L/R
// scroll) scrolls by L/R only; Cross and Circle while the cursor is out.
std::uint32_t map_frame(Guest *g, std::uint32_t self, std::uint32_t w) {
    State &s = state();
    const std::uint32_t pressed = pad(g, kPressed), repeat = pad(g, kRepeat);
    if (s.cursor && (pressed & kCancel) != 0u) {
        close_cursor(g, self, w, true, true);  // Circle: the cursor away, the map stays
        return kUp | kDown | kLeft | kRight | kConfirm | kCancel;
    }
    int dx = 0, dy = 0;
    if ((repeat & (kLeft | kStickLeft)) != 0u) dx = -1;
    else if ((repeat & (kRight | kStickRight)) != 0u) dx = 1;
    else if ((repeat & (kUp | kStickUp)) != 0u) dy = -1;
    else if ((repeat & (kDown | kStickDown)) != 0u) dy = 1;
    if (dx != 0 || dy != 0) {
        if (!s.cursor) {
            open_cursor(g, self, w);
        } else {
            const int next = rules::step(rooms_of(g, w, nullptr), s.room, dx, dy);
            if (next != s.room) {
                sound(g, 0u);
                cursor_to(g, self, w, next);
            }
        }
    }
    return kUp | kDown | kLeft | kRight | (s.cursor ? kConfirm | kCancel : 0u);
}

// menu 0x08A0689C (object, start point or -1): the map's frame. State 7 calls
// it every frame while the hand waits for a card (start -1), map open or not.
void run_map_frame(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    State &s = state();
    const std::uint32_t self = in.gpr[4];
    const std::uint32_t w = work(g);
    const bool from_hand = in.gpr[31] == kFromHand && in.gpr[5] == 0xFFFFFFFFu && w != 0u &&
                           g_ld32(g, w + kState) == kStateBoard;
    std::uint32_t mask = 0u;
    if (from_hand) {
        const std::uint32_t kind = g_ld32(g, map(w) + kMapKind);
        if (kind == 0u || kind == kMapClosed) {
            s.hand_seen = s.frame;
            if (s.cards && (pad(g, kPressed) & (kTriangle | kSelect)) != 0u) {
                close_cards(g, self, false);  // the game's Map and Customization, as their prompts say
            } else if (s.cards) {
                cards_frame(g, self, w);
                out.v0 = 1u;  // the hand waits
                return;
            }
            if ((pad(g, kPressed) & kSquare) != 0u && open_cards(g, w)) {
                out.v0 = 1u;
                return;
            }
        } else {
            if (s.cards) close_cards(g, self, false);
            if (kind == kMapOfRun && (g_ld32(g, map(w) + kMapFlags) & kMapClosing) == 0u) {
                s.map_seen = s.frame;
                mask = map_frame(g, self, w);
            }
        }
    }
    out.v0 = call_without(g, kMapFrame, in, mask);
    if (s.cursor && from_hand) {
        if (g_ld32(g, map(w) + kMapKind) != kMapOfRun || (g_ld32(g, map(w) + kMapFlags) & kMapClosing) != 0u)
            close_cursor(g, self, w, false, false);  // the map closing (Select): the cursor goes with it
        else
            show_legend(g, w, false);  // kept hidden whatever the frame drew
    }
}

// menu 0x08A02358 (object): the board's frame (state 7). After it, the prompt;
// when it has left the board, what was ours goes.
void run_board_step(Guest *g, const decomp::CallState &in, GuestRegs &out) {
    State &s = state();
    ++s.frame;
    const std::uint32_t w = work(g);
    if (w != s.work) {
        // Another Labyrinth: what was ours went with the old one's.
        s.prompt = s.name = s.shadow = s.plate = 0u;
        s.says = Prompt::None;
        s.cards = s.cursor = s.legend_hidden = false;
        s.work = w;
    }
    GuestRegs regs = arguments_of(in);
    decomp::call_original(g, kBoardStep, regs);
    out.v0 = regs.v0;
    if (w == 0u) return;
    if (g_ld32(g, w + kState) != kStateBoard) {
        s.cards = false;
        if (s.cursor) close_cursor(g, in.gpr[4], w, false, false);
        if (s.prompt != 0u) drop_prompt(g, w);
        return;
    }
    // Job Cards only with one held: Square does nothing without.
    const Prompt want = s.map_seen == s.frame && g_ld32(g, map(w) + kMapKind) == kMapOfRun ? Prompt::Rooms
                        : s.hand_seen == s.frame && rules::first_card(held(g, w)) >= 0  ? Prompt::JobCards
                                                                                        : Prompt::None;
    if (want == Prompt::None) {
        set_shown(g, s.prompt, false);
        return;
    }
    show_prompt(g, w, want);
}

struct Install {
    Install() {
        State &s = state();
        s.enabled = !flag("D012_NO_LABYRINTH_VIEW");
        s.trace = flag("D012_TRACE_LABYRINTH_VIEW");
        static const decomp::Override overrides[] = {
            {kBoardStep, "labyrinth_view_board_step", decomp::Module::MenuOverlay, decomp::Returns::Integer,
             &run_board_step},
            {kMapFrame, "labyrinth_view_map_frame", decomp::Module::MenuOverlay, decomp::Returns::Integer,
             &run_map_frame},
        };
        decomp::add_overrides(overrides, sizeof overrides / sizeof overrides[0], s.enabled);
        if (!s.enabled) std::cout << "[labyrinth-view] D012_NO_LABYRINTH_VIEW: no map cursor or Job Card look" << std::endl;
    }
} install;

}  // namespace
}  // namespace d012::labyrinth_view
