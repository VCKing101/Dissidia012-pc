#pragma once

// The player survey: when online/survey.json on main names an open survey, a
// notice over the title screen points to it, and the System page opens it in
// the browser. See d012_survey.cpp.
// MIT licence; see port/README.md.

namespace portablekit {
class HleRegistrar;
}

namespace d012::survey {

// Adds the System page's rows and the notice. Once, after the update check's
// (d012_updates.hpp), so its section follows Updates.
void install(portablekit::HleRegistrar &hle);

} // namespace d012::survey
