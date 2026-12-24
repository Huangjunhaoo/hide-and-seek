#include "initializer_effects.hpp"
#include <cstring>
#include <limits>
namespace {
float float_bits(std::uint32_t bits) noexcept { float out;std::memcpy(&out,&bits,4);return out; }
void copy_word(float& to, const float& from) noexcept {std::memcpy(&to,&from,4);}
bool aligned(const void* p,std::size_t alignment) noexcept {return reinterpret_cast<std::uintptr_t>(p)%alignment==0;}
bool overlaps(const void* a,std::size_t an,const void* b,std::size_t bn) noexcept {
    const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
    return x<y?y-x<an:x-y<bn;
}
}
namespace lf_initializer {
void mode5_gen_effects(lf_gen::State& gen,float current_modify) noexcept {
    for(auto& motion:gen.motion) {
        // frequency and minimum_segment_frames are intentionally retained.
        motion.preserved=0.f;
        motion.current_rate=1.f;
        motion.target_rate=1.f;
        motion.rate_step=0.f;
        motion.amplitude=float_bits(0x3f19999a);
        motion.amplitude_target=float_bits(0x3f19999a);
        motion.amplitude_smoothing=float_bits(0x3d053120);
        motion.phase=0.f;
        motion.segment_frames=1000.f;
        motion.frame_index=0;
        motion.output=0.f;
        motion.previous_sign=0;
    }
    gen.tape_stop=0.;
    gen.stop_offset=0.f;
    copy_word(gen.depth,current_modify);
}
void phase_recall(lostfound_audio_control::State& audio,std::uint32_t slot,
                  float target_subdivision) noexcept {
    copy_word(audio.slot[slot].phase,audio.slot[slot^1u].phase);
    copy_word(audio.slot[slot].applied_subdivision,target_subdivision);
}
void mode5_effects(lf_gen::State& gen,lostfound_audio_control::State& audio,
                   std::uint32_t slot,float target_subdivision) noexcept {
    mode5_gen_effects(gen,audio.slot[slot].modify);
    phase_recall(audio,slot,target_subdivision);
}
static_assert(std::numeric_limits<float>::is_iec559&&sizeof(float)==4&&sizeof(double)==8);
}
extern "C" unsigned lf_initializer_gen_state_bytes(){return sizeof(lf_gen::State);}
extern "C" unsigned lf_initializer_audio_state_bytes(){return sizeof(lostfound_audio_control::State);}
extern "C" int lf_initializer_mode5_effects(lf_gen::State* gen,
    lostfound_audio_control::State* audio,std::uint32_t slot,float target_subdivision) {
    if(!gen||!audio||slot>1||!aligned(gen,alignof(lf_gen::State))||
       !aligned(audio,alignof(lostfound_audio_control::State))||
       overlaps(gen,sizeof(*gen),audio,sizeof(*audio)))return -1;
    lf_initializer::mode5_effects(*gen,*audio,slot,target_subdivision);return 0;
}
