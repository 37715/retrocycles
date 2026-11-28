// Read-only inspection of a selected Windows installation or player profile.
#ifndef AA_LEGACY_IMPORT_H
#define AA_LEGACY_IMPORT_H

#include <map>
#include <string>
#include <vector>

namespace legacyimport {
struct Binding {
    int key;
    std::string action;
    int player;
};
struct Settings {
    std::map<std::string,std::string> camera;
    std::vector<Binding> bindings;
    std::string wallPath;
    std::vector<std::string> sources;
    std::vector<std::string> notes;
};
struct Candidate {
    std::string name,root;
};
Settings inspect(const std::string& root);
bool isCameraSetting(const std::string& name);
std::vector<Candidate> steamGames();
}
#endif
