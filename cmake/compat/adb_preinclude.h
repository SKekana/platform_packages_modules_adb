#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Pre-include Abseil logging headers (pulled in by modern Protobuf .pb.h files)
// so their include guards are already set before <android-base/logging.h> is
// included and Android's LOG(DEBUG)/CHECK macros always win.
#if __has_include(<absl/log/log.h>)
#include <absl/log/log.h>
#endif
#if __has_include(<absl/log/check.h>)
#include <absl/log/check.h>
#endif
