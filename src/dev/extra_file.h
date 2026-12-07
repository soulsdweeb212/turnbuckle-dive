// td-extra-characters.json, beside the settings file: what the user gave the game's extra characters, each part in a
// section of its own. "characters" is the Extra Characters window's (each character's name, height and weight, the
// wrestler it borrows its moves from, the character whose head it wears, its costumes), and "profiles" the Profile
// Move Editor's (the edited move profiles: each one's name, the profile it starts from and the moves given to it).
// Each window reads and writes only its own section and keeps the others as they are. Version 0.1.0 and those before
// it called the file td-alt-wrestler.json: when only that file is there, it is renamed the first time the file is
// wanted. C++ only.
#ifndef TD_EXTRA_FILE_H
#define TD_EXTRA_FILE_H

#include <string>

#include <nlohmann/json.hpp>

namespace td {

// The file's path, after renaming the old file when it is the only one.
std::string ExtraFilePath();

// The file's sections: an empty object when there is no file. When the file is there but is not a JSON object, it
// gives an empty object and says why in *problem (otherwise left empty).
nlohmann::json ExtraFileRead(std::string* problem);

// Writes one section, or takes it out when `value` is null, and keeps the others. The file is written whole to a file
// beside it first, which then takes its place, so a program that stops halfway leaves the old one. False when it
// cannot be written.
bool ExtraFileWrite(const char* section, const nlohmann::json& value);

} // namespace td

#endif
