// Same per-printer material cache as orca_plus/printer_tab.py. Only material
// fields cross tabs. Neither editor ever writes the other editor's app config.
namespace {
using PrinterColours = std::map<std::string, std::string>;

std::string palette_slot(size_t index)
{
    if (!index) return "filament";
    return std::string(index < 10 ? "filament_0" : "filament_") + std::to_string(index);
}

struct PrinterPaletteCache
{
    using Path = std::filesystem::path;
    Path profile, primary, sessions;

    PrinterPaletteCache() : profile(std::filesystem::u8path(data_dir()))
    {
        wxString value;
        primary = wxGetEnv("ORCA_PLUS_ORIGINAL_PROFILE", &value) && !value.empty()
            ? std::filesystem::u8path(into_u8(value)) : profile;
        sessions = wxGetEnv("ORCA_PLUS_SESSION_ROOT", &value) && !value.empty()
            ? std::filesystem::u8path(into_u8(value)) : primary.parent_path() / "PrinterTabs";
    }

    Path material_path(const std::string &name) const
    {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned count = 0;
        if (EVP_Digest(name.data(), name.size(), digest, &count, EVP_sha256(), nullptr) != 1)
            throw std::runtime_error("Cannot locate printer materials");
        const char hex[] = "0123456789abcdef";
        std::string key;
        for (unsigned i = 0; i < count; ++i) {
            key += hex[digest[i] >> 4];
            key += hex[digest[i] & 15];
        }
        return sessions / "materials" / (key + ".json");
    }

    static PrinterColours snapshot(AppConfig &config, const std::string &name)
    {
        PrinterColours row;
        for (const char *key : {"filament_colors", "filament_color_types", "filament_multi_colors",
                                "filament_is_mixed", "filament_mixed_components", "filament_mixed_sublayer_ratios",
                                "filament_mixed_gradient", "filament_mixed_gradient_range", "filament_mixed_gradient_curve",
                                "filament_mixed_gradient_per_part", "extruder_ams_count", "flush_volumes_matrix",
                                "flush_volumes_vector", "flush_volumes_nozzle_types", "flush_multiplier"})
            if (config.has_printer_setting(name, key))
                row.emplace(key, config.get_printer_setting(name, key));
        for (size_t i = 0; i < 1000; ++i) {
            const auto key = palette_slot(i);
            const auto preset = config.get_printer_setting(name, key);
            if (preset.empty()) break;
            row.emplace(key, preset);
        }
        return row;
    }

    void save(const std::string &name, const PrinterColours &row) const
    {
        if (name.empty() || !row.count("filament")) return;
        try {
            const auto path = material_path(name);
            std::filesystem::create_directories(path.parent_path());
            const nlohmann::json state = {{"machine", name}, {"palette", row},
                                           {"slots", {{"filaments", nlohmann::json::array()}}}};
            wxTempFile file(from_u8(path.u8string()));
            if (file.IsOpened() && file.Write(from_u8(state.dump()), wxConvUTF8))
                file.Commit();
        } catch (const std::exception &) {
            BOOST_LOG_TRIVIAL(warning) << "Could not cache printer materials";
        }
    }

    static nlohmann::json read(const Path &path)
    {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec) || std::filesystem::file_size(path, ec) > 16 * 1024 * 1024)
            return {};
        // OrcaSlicer.conf has a trailing checksum after the JSON object.
        std::ifstream input(path, std::ios::binary);
        nlohmann::json data;
        if (input) input >> data;
        return data;
    }

    PrinterColours load(AppConfig &config, const std::string &name) const
    {
        auto row = snapshot(config, name);
        auto import = [&row](const nlohmann::json &value) {
            if (!value.is_object() || !value.contains("filament") || !value["filament"].is_string() ||
                value["filament"].get_ref<const std::string &>().empty()) return;
            PrinterColours next;
            for (auto it = value.begin(); it != value.end(); ++it)
                if (it.value().is_string() && (it.key().find("filament") == 0 || it.key().find("flush_") == 0 ||
                                                it.key() == "extruder_ams_count"))
                    next.emplace(it.key(), it.value().get<std::string>());
            row = std::move(next);
        };
        try {
            const auto stored = read(material_path(name));
            if (stored.is_object() && stored.value("machine", "") == name && stored.contains("palette"))
                import(stored["palette"]);
        } catch (const std::exception &) {}
        // A live editor has priority over the last closed tab, as in the + menu.
        auto newest = std::filesystem::file_time_type::min();
        auto look_at = [&](const Path &peer) {
            try {
                if (std::filesystem::equivalent(peer, profile)) return;
                const auto file = peer / "OrcaSlicer.conf";
                const auto stamp = std::filesystem::last_write_time(file);
                if (stamp <= newest) return;
                const auto data = read(file);
                if (!data.is_object() || !data.contains("presets") || data["presets"].value("machine", "") != name ||
                    !data.contains("orca_presets")) return;
                for (const auto &item : data["orca_presets"])
                    if (item.is_object() && item.value("machine", "") == name) {
                        import(item);
                        newest = stamp;
                        break;
                    }
            } catch (const std::exception &) {}
        };
        look_at(primary);
        std::error_code ec;
        for (std::filesystem::directory_iterator it(sessions, ec), end; !ec && it != end; it.increment(ec)) {
            const auto &peer = it->path();
            try {
                if (peer.filename().u8string().find("project-") != 0 || std::filesystem::is_symlink(peer)) continue;
                const auto meta = read(peer / ".orca-plus-session.json");
                if (!meta.is_object() || meta.value("version", 0) != 1 ||
                    !std::filesystem::equivalent(std::filesystem::u8path(meta.value("source", "")), primary)) continue;
                const auto pid = meta.value("pid", 0L);
                if (pid > 0 && pid != wxGetProcessId() && wxProcess::Exists(pid)) look_at(peer);
            } catch (const std::exception &) {}
        }
        return row;
    }
};
} // namespace
