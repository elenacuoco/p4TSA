#ifndef __FFTWPLANNERLOCK_HPP
#define __FFTWPLANNERLOCK_HPP

#include <mutex>

namespace tsa {

    /// The one mutex every FFTW planner call of the library takes: plan creation and destruction are not thread-safe in FFTW.
    inline std::mutex& FftwPlannerMutex() {
        static std::mutex m;
        return m;
    }

}

#endif
