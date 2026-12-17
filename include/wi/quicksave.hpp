#pragma once
#include "wi/squad.hpp"
#include <filesystem>
#include <string>
#include <string_view>

namespace wi {
// UI state is kept separate from simulation data. Window pixel size and
// input gestures are deliberately local to the machine performing the load.
struct TrialView {
    viewport::Point origin{};
    double zoom=1;
    bool smooth=true;
};

enum class SaveResult { ok, missing, incompatible, damaged, io };

struct QuickSave {
    static std::string encode(const Session&,const ux::Squad&,TrialView);
    static SaveResult decode(std::string_view,Session&,ux::Squad&,TrialView&,Nanoseconds now);
    static SaveResult write(const std::filesystem::path& directory,
                            const Session&,const ux::Squad&,TrialView);
    static SaveResult read(const std::filesystem::path& directory,
                           Session&,ux::Squad&,TrialView&,Nanoseconds now,bool previous=false);
};
} // namespace wi
