#include "readable_spectral.hpp"
#include "readable_fft128.hpp"
namespace {
void fft_adapter(float* input,float* output,std::uint32_t inverse,void* context) {
    lostfound_fft128::real128(input,output,*static_cast<const lostfound_fft128::Tables*>(context),inverse!=0);
}
}
extern "C" int full_spectral_worker(lostfound_spectral::State* state,
    lostfound_spectral::Buffers buffers,lostfound_spectral::Workspace* workspace,
    const lostfound_spectral::Tables* tables,const lostfound_spectral::Parameters* parameters,
    const lostfound_fft128::Tables* fft_tables) {
    return lostfound_spectral::worker(*state,buffers,*workspace,*tables,*parameters,
        {fft_adapter,const_cast<lostfound_fft128::Tables*>(fft_tables)});
}
extern "C" void full_spectral_make_host_tables(lostfound_spectral::Tables* tables,
    lostfound_fft128::Tables* fft_tables) {
    lostfound_spectral::make_host_tables(*tables);lostfound_fft128::make_host_tables(*fft_tables);
}
