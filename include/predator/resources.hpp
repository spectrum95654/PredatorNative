#pragma once
#include "predator/osd_protocol.hpp"
#include <filesystem>
#include <vector>
namespace predator {
// Root is imported original OSD directory (seven size folders). No copies in source package.
std::filesystem::path osd_asset(const std::filesystem::path& root,OsdState,unsigned dpi);
// Imported archive root, not the OSD subdirectory. No third-party asset bytes embedded.
enum class GraphicKind { ProfileIcon, Logo };
struct GraphicResource { GraphicKind kind; const wchar_t* relative_path; };
const std::array<GraphicResource,33>& graphic_catalog() noexcept;
std::filesystem::path profile_icon(const std::filesystem::path& root,Profile);
std::vector<std::filesystem::path> missing_graphic_assets(const std::filesystem::path& root);
std::vector<std::filesystem::path> missing_osd_assets(const std::filesystem::path& root);
}
