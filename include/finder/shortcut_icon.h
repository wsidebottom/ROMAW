#pragma once

#include "finder/files.h"
#include "finder_metadata/icons.h"

namespace finder {

// The reader supplies decoded payloads for compressed icon resources.
bool save_application_icon(const MacFile& application, const fs::path& icon,
                          const std::function<Bytes(uint32_t, int, size_t)>& read_compressed);
bool save_application_icon(const FinderIcon& family, const fs::path& icon);
bool save_native_application_icon(const fs::path& application, const fs::path& icon);

}
