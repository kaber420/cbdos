#pragma once

#include "cbdos/audio.hpp"
#include <string>

namespace cbdos {
namespace audio {

bool parseTrackMetadata(const std::string& filepath, TrackMetadata& out);

} // namespace audio
} // namespace cbdos
