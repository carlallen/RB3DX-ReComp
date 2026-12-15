// rb3dx - ReXGlue Recompiled Project

#include "dlc_folder.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/string/text.h>
#include <rex/xam/content_manager.h>

namespace rb3dx {
namespace {

namespace fs = std::filesystem;

using ContentId = std::array<u8, 20>;

std::string NameOf(const rex::xam::PackageInfo& info) {
  const auto english = info.display_names.find(rex::kernel::XLanguage::kEnglish);
  if (english != info.display_names.end() && !english->second.empty()) {
    return rex::string::ToUTF8(english->second);
  }
  if (!info.display_names.empty()) {
    return rex::string::ToUTF8(info.display_names.begin()->second);
  }
  return "(no name)";
}

bool IsNotes(const fs::path& path) {
  std::string name = rex::string::PathToUTF8(path.filename());
  std::transform(name.begin(), name.end(), name.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return name.starts_with("readme") || name.ends_with(".md") || name.ends_with(".txt") ||
         name == ".gitkeep" || name == "desktop.ini" || name == "thumbs.db";
}

std::vector<fs::path> ListFiles(const fs::path& folder) {
  std::vector<fs::path> files;
  std::error_code error;
  for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied,
                                           error),
       end;
       !error && it != end; it.increment(error)) {
    if (it->is_regular_file(error) && !IsNotes(it->path())) {
      files.push_back(fs::absolute(it->path(), error));
    }
  }
  if (error) {
    REXLOG_WARN("dlc: could not read all of '{}': {}", rex::string::PathToUTF8(folder),
                error.message());
  }
  std::sort(files.begin(), files.end());
  return files;
}

}  // namespace

void SyncDlcFolder(rex::kernel::TitleRuntime& title, const fs::path& folder) {
  std::error_code error;
  if (!fs::is_directory(folder, error)) {
    REXLOG_INFO("dlc: no folder '{}', skipped", rex::string::PathToUTF8(fs::absolute(folder, error)));
    return;
  }

  rex::xam::IContentManager& content = title.GetContentManager();
  const u32 title_id = title.GetTitleID();

  std::map<ContentId, rex::xam::InstalledPackage> installed;
  for (auto& package : content.ListInstalledPackages()) {
    installed.emplace(package.info.content_id, std::move(package));
  }

  std::set<ContentId> present;
  int added = 0, already = 0, enabled_again = 0, skipped = 0, failed = 0;

  for (const fs::path& path : ListFiles(folder)) {
    const std::string shown = rex::string::PathToUTF8(path.lexically_relative(fs::absolute(folder)));

    auto info = content.InspectPackage(path);
    if (!info) {
      REXLOG_WARN("dlc: skipped '{}', not a content package ({})", shown,
                  info.error().GetDescription());
      ++skipped;
      continue;
    }
    if (info->title_id != title_id) {
      REXLOG_WARN("dlc: skipped '{}', it is for title {:08X}, not {:08X}", shown, info->title_id,
                  title_id);
      ++skipped;
      continue;
    }
    if (!present.insert(info->content_id).second) {
      REXLOG_WARN("dlc: skipped '{}', another file in the folder is the same package", shown);
      ++skipped;
      continue;
    }

    if (auto it = installed.find(info->content_id); it != installed.end()) {
      if (!it->second.enabled) {
        if (auto result = content.SetContentEnabled(it->second.data, true); result) {
          REXLOG_INFO("dlc: enabled '{}' again ({})", shown, NameOf(*info));
          ++enabled_again;
        } else {
          REXLOG_ERROR("dlc: could not enable '{}': {}", shown, result.error().GetDescription());
          ++failed;
        }
      } else {
        ++already;
      }
      continue;
    }

    auto result = content.InstallContent(path, {.require_running_title = true, .extract = false});
    if (!result) {
      // An SVOD package cannot stay in place. Those are rare for songs, so copy it in instead.
      REXLOG_WARN("dlc: '{}' cannot be used in place ({}), copying it in instead", shown,
                  result.error().GetDescription());
      result = content.InstallContent(path, {.require_running_title = true, .extract = true});
    }
    if (result) {
      REXLOG_INFO("dlc: installed '{}' ({})", shown, NameOf(*info));
      ++added;
    } else {
      REXLOG_ERROR("dlc: could not install '{}': {}", shown, result.error().GetDescription());
      ++failed;
    }
  }

  // A package that was installed in place but whose file has left the folder.
  int disabled = 0;
  for (const auto& [id, package] : installed) {
    if (!package.in_place || !package.enabled || present.contains(id)) {
      continue;
    }
    if (auto result = content.SetContentEnabled(package.data, false); result) {
      REXLOG_INFO("dlc: disabled '{}', its file is no longer in the folder", NameOf(package.info));
      ++disabled;
    } else {
      REXLOG_ERROR("dlc: could not disable '{}': {}", NameOf(package.info),
                   result.error().GetDescription());
    }
  }

  REXLOG_INFO(
      "dlc: {} packages in '{}': {} new, {} already installed, {} enabled again, {} disabled, "
      "{} skipped, {} failed",
      present.size(), rex::string::PathToUTF8(fs::absolute(folder)), added, already, enabled_again,
      disabled, skipped, failed);
}

}  // namespace rb3dx
