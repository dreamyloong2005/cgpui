#include "cgpui/media/decoder.hpp"

namespace cgpui::media {

bool Decoder::audio_finished() const { return false; }
bool Decoder::video_finished() const { return false; }
std::optional<Time> Decoder::next_audio_pts() const { return {}; }

} // namespace cgpui::media
