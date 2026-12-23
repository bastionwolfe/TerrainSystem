#include "BenchmarkSupport.h"
#include <cerrno>
#include <cstring>
#ifdef __linux__
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif


namespace {
#ifdef __linux__
    // Per-thread hardware counters, enabled only during the read loop.
    class CacheCounters {
        int refs=-1, misses=-1;
        static int openCounter(std::uint64_t config, int group) {
            perf_event_attr attr{};
            attr.size=sizeof(attr); attr.type=PERF_TYPE_HARDWARE; attr.config=config;
            attr.disabled=1; attr.exclude_kernel=1; attr.exclude_hv=1;
            attr.read_format=PERF_FORMAT_GROUP | PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
            return static_cast<int>(syscall(SYS_perf_event_open,&attr,0,-1,group,PERF_FLAG_FD_CLOEXEC));
        }
    public:
        CacheCounters() {
            refs=openCounter(PERF_COUNT_HW_CACHE_REFERENCES,-1);
            if(refs>=0) misses=openCounter(PERF_COUNT_HW_CACHE_MISSES,refs);
            if(!available()) std::cout << "Hardware counters unavailable: " << std::strerror(errno) << '\n';
        }
        ~CacheCounters() { if(misses>=0) close(misses); if(refs>=0) close(refs); }
        CacheCounters(const CacheCounters&)=delete;
        CacheCounters& operator=(const CacheCounters&)=delete;
        bool available() const { return refs>=0 && misses>=0; }
        bool start() const {
            return available() && ioctl(refs,PERF_EVENT_IOC_RESET,PERF_IOC_FLAG_GROUP)==0 &&
                   ioctl(refs,PERF_EVENT_IOC_ENABLE,PERF_IOC_FLAG_GROUP)==0;
        }
        void finish() const {
            struct Result { std::uint64_t nr, enabled, running, values[2]; } result{};
            if(ioctl(refs,PERF_EVENT_IOC_DISABLE,PERF_IOC_FLAG_GROUP)!=0 ||
               read(refs,&result,sizeof(result))!=static_cast<ssize_t>(sizeof(result)) ||
               result.nr!=2 || result.running==0 || result.running!=result.enabled) {
                std::cout << "  Hardware counts unavailable or multiplexed; not reported.\n"; return;
            }
            std::cout << "  Cache references=" << result.values[0] << ", misses=" << result.values[1];
            if(result.values[0]) std::cout << ", miss ratio=" << 100.0*result.values[1]/result.values[0] << '%';
            std::cout << '\n';
        }
    };
#endif
}
int main() try {
    std::cout << "Terrain cache probe (timing + optional Linux hardware events)\n"
              << "Seed: " << Bench::seed << "; warm-up before each timed loop; three alternating-order trials per access pattern.\n";
#ifdef __linux__
    CacheCounters counters;
#else
    std::cout << "Hardware cache counters unavailable on this platform; timing only.\n";
#endif
    constexpr int side=2048;
    const auto ordered=Bench::coordinates(side);
    auto shuffled=ordered;
    std::mt19937 generator(Bench::seed);
    std::shuffle(shuffled.begin(),shuffled.end(),generator);
    Terrain::TerrainMap map(side,side);
    Bench::initialize(map,ordered);
    auto workload=[&](const auto& coords){
        std::int64_t sum=0;
        for(auto c:coords) sum+=map.getTile(c).height;
        return sum;
    };
    const auto expected=workload(ordered);
    for(int trial=0;trial<3;++trial) {
        for(int order=0;order<2;++order) {
            const bool random=(order+trial)%2!=0;
            const auto& coords=random?shuffled:ordered;
            if(workload(coords)!=expected) throw std::runtime_error("Cache fixture mismatch");
#ifdef __linux__
            const bool started=counters.start();
#endif
            const auto sample=Bench::measure([&]{return workload(coords);});
#ifdef __linux__
            if(started) counters.finish();
            else if(counters.available()) std::cout << "  Could not enable hardware counters.\n";
#endif
            if(sample.checksum!=static_cast<double>(expected)) throw std::runtime_error("Cache checksum mismatch");
            std::cout << (random?"Shuffled":"Sequential") << " trial " << trial+1 << ": "
                      << sample.seconds*1e9/coords.size() << " ns/op; checksum=" << expected << '\n';
        }
    }
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
