#include "model/Snapshot.hpp"

#include <json.hpp>

#include <filesystem>
#include <fstream>

namespace stocks::model {

std::string snapshot_json(const Snapshot& s) {
    nlohmann::json j;
    j["version"] = 1;
    j["updated"] = s.updated;
    j["demo"] = s.demo;
    j["items"] = nlohmann::json::array();
    for (const auto& it : s.items)
        j["items"].push_back({{"symbol", it.symbol}, {"label", it.label}, {"price", it.price},
                              {"change", it.change}, {"dir", it.dir}});
    return j.dump(2) + "\n";
}

bool write_snapshot(const std::string& path, const Snapshot& s) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << snapshot_json(s);
        if (!f) return false;
    }
    // rename is atomic: the tile's file monitor never sees half a file.
    fs::rename(tmp, path, ec);
    return !ec;
}

}  // namespace stocks::model
