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
    std::map<std::string,std::string> preferences;
    std::map<std::string,std::string> textures; // fixed game-relative destination -> inspected source
    std::vector<Binding> bindings;
    std::string wallPath;
    std::vector<std::string> sources;
    std::vector<std::string> notes;
    size_t skipped=0;
};
struct Candidate {
    std::string name,root,profile;
};
Settings inspect(const std::string& root);
Settings inspect(const Candidate& game);
bool isCameraSetting(const std::string& name);
bool validCameraSetting(const std::string& name,const std::string& value);
bool validPreference(const std::string& name,const std::string& value);
std::vector<Candidate> steamGames();
}
#endif
