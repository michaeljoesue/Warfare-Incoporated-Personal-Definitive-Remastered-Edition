#pragma once
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

// The original sound library, read from the folder next to the art or from
// the archive it is kept in. Names come from the project's own list.
namespace wi::copper::ui {
using Wave=std::shared_ptr<const std::vector<float>>;
class SoundBank {
    struct Entry { std::size_t at=0,packed=0,full=0; int method=0; };
    std::filesystem::path folder;
    std::string archive;
    std::map<std::string,Entry> entries;
    std::map<std::string,std::string> files;
    std::map<std::string,Wave> ready;
    std::string fetch(const std::string& file) const;
public:
    void open(const std::filesystem::path& folder,const std::filesystem::path& list);
    const std::filesystem::path& root() const { return folder; }
    int names() const { return int(files.size()); }
    bool knows(const std::string& name) const { return files.contains(name); }
    Wave wave(const std::string& name);
    // Every named sound decodes. Used by the library check.
    int audit();
};
std::string inflate(const std::string& raw,std::size_t size);
}
