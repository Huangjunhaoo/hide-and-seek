#include "pure_engine_startup.hpp"
#include <cstring>
#include <type_traits>
#include <cstddef>
namespace lf_engine {
namespace {
template<class T>void clear_owned(T& value) noexcept {
    static_assert(std::is_trivially_copyable<T>::value);std::memset(&value,0,sizeof(value));
}
}
bool cold_owned_initialize(State& s,StartupStorage& storage,lf_foreground::State& mailbox,
    AudioMailboxBuffers& audio_buffers,lf_startup::MathProfile profile) noexcept {
    if(profile!=lf_startup::MathProfile::reference_semantic&&profile!=lf_startup::MathProfile::host)return false;
    // All these original owned numerical fields are BSS in the fixed image.
    // StartupNumerics subsequently restores named .data seeds and selective
    // BAE0/BED0/initializer writes, instead of C++ default member values.
    clear_owned(s.audio);clear_owned(s.lifecycle);clear_owned(s.last_control);clear_owned(s.receiver);
    clear_owned(s.spectral_workspace);clear_owned(s.fft128_tables);clear_owned(s.fft512_tables);
    clear_owned(s.analysis_window);clear_owned(s.capture_ring);clear_owned(mailbox);clear_owned(audio_buffers);
    s.control_tables=lf_control::Tables{};s.initializer_status=0;
    for(unsigned i=0;i<2;++i)for(unsigned c=0;c<2;++c){
        // Only the current logical representation is authoritative. Keep the
        // host view tag intact; the next borrower may change representation.
        std::memset(s.bank.main[i][c].bytes(),0,lf_buffers::main_bytes);
        std::memset(s.bank.short_ring[i][c].data(),0,lf_buffers::short_float_count*sizeof(float));
    }
    const auto bindings=initializer_bindings(s);const auto fixed=initializer_storage(s);
    lf_startup::Borrowed b{};b.kernels=&bindings;b.fixed_storage=&fixed;
    for(unsigned i=0;i<2;++i){auto& slot=s.rack.slot[i];
        b.swell_parameters[i]=&slot.swell_parameters;b.pitch_parameters[i]=&slot.pitch_parameters;
        b.ensemble_parameters[i]=&slot.ensemble_parameters;b.impulse_parameters[i]=&slot.impulse_parameters;
        b.gen_parameters[i]=&slot.gen_parameters;b.spectral_parameters[i]=&slot.spectral_parameters;
        b.impulse_targets[i]=&slot.impulse_targets;
    }
    b.globals=&s.rack.globals;b.capture=&s.rack.capture;b.capture_filter=&s.rack.capture_filter;
    b.analysis=&s.analysis;b.analysis_workspace=&s.analysis_workspace;b.analysis_tables=&s.analysis_tables;
    b.glue=&s.audio.shared.glue;b.spectral_tables=&s.spectral_tables;b.numeric=&storage.numeric;
    if(!lf_startup::initialize_owned(b,profile))return false;
    static_assert(sizeof(s.fft512_tables)==sizeof(storage.numeric.fft512_inputs));
    static_assert(sizeof(s.fft128_tables)==sizeof(storage.numeric.fft128_inputs));
    static_assert(offsetof(lostfound_fft512::Tables,real_twiddle)==512*sizeof(float));
    static_assert(offsetof(lostfound_fft128::Tables,real_twiddle)==128*sizeof(float));
    std::memcpy(s.fft512_tables.complex_twiddle,storage.numeric.fft512_inputs,512*sizeof(float));
    std::memcpy(s.fft512_tables.real_twiddle,storage.numeric.fft512_inputs+512,512*sizeof(float));
    std::memcpy(s.fft128_tables.complex_twiddle,storage.numeric.fft128_inputs,128*sizeof(float));
    std::memcpy(s.fft128_tables.real_twiddle,storage.numeric.fft128_inputs+128,128*sizeof(float));
    std::memcpy(s.analysis_window,storage.numeric.window512,sizeof(s.analysis_window));
    // compression_A is a derived diagnostic, with no independently mapped
    // boot RAM field. At glue0 its declared control equation evaluates to1.
    s.audio.shared.glue.stream.compression_A=1.f;
    lf_rack::Context context{};context.state=&s.rack;context.audio_frame=&s.audio;
    lf_rack::synchronize_common(context);return true;
}
}
