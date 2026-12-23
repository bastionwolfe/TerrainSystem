#include "BenchmarkSupport.h"
#include <atomic>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>


namespace allocationProbe {
    struct Header { void* base; std::size_t bytes; };
    std::atomic<std::size_t> live{0}, peak{0}, calls{0};
    void* allocate(std::size_t bytes, std::size_t alignment) {
        alignment = std::max(alignment, alignof(Header));
        const auto size = std::max(bytes, std::size_t{1});
        const auto max = std::numeric_limits<std::size_t>::max();
        if (alignment > max - sizeof(Header) || size > max - sizeof(Header) - alignment)
            throw std::bad_alloc();
        const auto total = size + sizeof(Header) + alignment;
        void* base = nullptr;
        while (!(base = std::malloc(total))) {
            const auto handler = std::get_new_handler();
            if (!handler) throw std::bad_alloc();
            handler();
        }
        void* ptr = static_cast<unsigned char*>(base) + sizeof(Header);
        std::size_t space = total - sizeof(Header);
        if (!std::align(alignment, size, ptr, space)) {
            std::free(base); throw std::bad_alloc();
        }
        ::new (static_cast<unsigned char*>(ptr) - sizeof(Header)) Header{base, bytes};
        const auto current = live.fetch_add(bytes, std::memory_order_relaxed) + bytes;
        auto previous = peak.load(std::memory_order_relaxed);
        while (previous < current && !peak.compare_exchange_weak(previous, current, std::memory_order_relaxed)) {}
        calls.fetch_add(1, std::memory_order_relaxed);
        return ptr;
    }
    void release(void* ptr) noexcept {
        if (!ptr) return;
        auto* h = reinterpret_cast<Header*>(static_cast<unsigned char*>(ptr) - sizeof(Header));
        live.fetch_sub(h->bytes, std::memory_order_relaxed);
        std::free(h->base);
    }
    struct Snapshot { std::size_t bytes, high, count; };
    Snapshot snapshot() noexcept { return {live.load(), peak.load(), calls.load()}; }
    void resetPeak() noexcept { peak.store(live.load()); }
}
void* operator new(std::size_t n) { return allocationProbe::allocate(n, alignof(std::max_align_t)); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void* operator new(std::size_t n, std::align_val_t a) { return allocationProbe::allocate(n, static_cast<std::size_t>(a)); }
void* operator new[](std::size_t n, std::align_val_t a) { return ::operator new(n,a); }
void operator delete(void* p) noexcept { allocationProbe::release(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete[](p); }
void operator delete(void* p, std::align_val_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::align_val_t a) noexcept { ::operator delete(p,a); }
void operator delete(void* p, std::size_t, std::align_val_t a) noexcept { ::operator delete(p,a); }
void operator delete[](void* p, std::size_t, std::align_val_t a) noexcept { ::operator delete[](p,a); }

namespace {
    using namespace Terrain;
    struct DenseTile { TerrainTile tile; TerrainDetail detail; };
    constexpr std::int32_t side = 512;
    constexpr std::size_t count = static_cast<std::size_t>(side)*side;
    double mib(std::size_t n) { return n/1048576.0; }
    void validateProbe() {
        const auto before=allocationProbe::snapshot();
        void* p=::operator new(123);
        void* q=::operator new(97, std::align_val_t{64});
        const auto during=allocationProbe::snapshot();
        const bool valid=during.bytes-before.bytes==220 && during.count-before.count==2 &&
                         reinterpret_cast<std::uintptr_t>(q)%64==0;
        ::operator delete(q,std::align_val_t{64}); ::operator delete(p);
        if (!valid || allocationProbe::snapshot().bytes!=before.bytes)
            throw std::runtime_error("Allocation tracker self-check failed");
    }
}
int main() try {
    validateProbe();
    auto coords=Bench::coordinates(side);
    std::mt19937 generator(Bench::seed);
    std::shuffle(coords.begin(),coords.end(),generator);
    const auto denseBefore=allocationProbe::snapshot();
    allocationProbe::Snapshot denseAfter{};
    {
        std::vector<DenseTile> dense(count);
        dense.front().tile.height=1;
        denseAfter=allocationProbe::snapshot();
        if (denseAfter.bytes-denseBefore.bytes < count*sizeof(DenseTile) || dense.front().tile.height!=1)
            throw std::runtime_error("Dense allocation not observed");
    }
    if (allocationProbe::snapshot().bytes!=denseBefore.bytes) throw std::runtime_error("Dense allocation not released");
    const auto denseBytes=denseAfter.bytes-denseBefore.bytes;
    std::cout << "512 x 512; measured requested heap bytes (MiB), not RSS\n"
              << "Dense allocated: " << std::fixed << std::setprecision(3) << mib(denseBytes) << " MiB\n"
              << "density,entries,base_MiB,live_MiB,peak_MiB,after_removal_MiB,allocation_calls,after_destroy_bytes\n";
    for (int density : {0,1,5,10,25,50,75,100}) {
        const auto n=count*static_cast<std::size_t>(density)/100;
        const auto before=allocationProbe::snapshot();
        allocationProbe::resetPeak();
        allocationProbe::Snapshot base{}, full{}, cleared{};
        {
            TerrainMap map(side,side);
            base=allocationProbe::snapshot();
            for (std::size_t i=0;i<n;++i) map.applyDeformation({coords[i],SubTileIndex::NorthWest},1000);
            full=allocationProbe::snapshot();
            for (std::size_t i=0;i<n;++i) {
                if (!map.getTile(coords[i]).hasDetail) throw std::runtime_error("Missing detail");
                map.applyDeformation({coords[i],SubTileIndex::NorthWest},-1000);
                if (map.getTile(coords[i]).hasDetail) throw std::runtime_error("Detail not removed");
            }
            cleared=allocationProbe::snapshot();
        }
        const auto after=allocationProbe::snapshot();
        if (after.bytes != before.bytes || full.bytes-before.bytes < count*sizeof(TerrainTile)+n*sizeof(TerrainDetail))
            throw std::runtime_error("Allocation accounting mismatch");
        std::cout << density << ',' << n << ',' << mib(base.bytes-before.bytes) << ','
                  << mib(full.bytes-before.bytes) << ',' << mib(full.high-before.bytes) << ','
                  << mib(cleared.bytes-before.bytes) << ',' << full.count-before.count << ','
                  << after.bytes-before.bytes << '\n';
    }
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
