#include "cpu/o3/spectre_probe.hh"
#include <cstdio>

#define SAB_DEBUG 1

#if SAB_DEBUG
#define SAB_LOG(...) std::printf(__VA_ARGS__)
#else
#define SAB_LOG(...)
#endif

namespace gem5
{
namespace o3
{

SpectreProbe* SpectreProbe::instance = nullptr;

// ======================
// FETCH EVENT
// ======================
void
SpectreProbe::onFetch(Addr pc, InstSeqNum sn, Tick tick)
{
    SAB_LOG("[SAB][FETCH]        pc=0x%lx sn=%lu tick=%lu\n",
            pc, sn, tick);
}


// ======================
// SPECULATIVE LOAD
// ======================
void
SpectreProbe::onSpecLoad(Addr pc, InstSeqNum sn, Tick tick, bool cacheMiss)
{
    SAB_LOG("[SAB][SPEC_LOAD]    pc=0x%lx sn=%lu tick=%lu cache_miss=%d\n",
            pc, sn, tick, cacheMiss ? 1 : 0);
}


// ======================
// SPECULATIVE STORE
// ======================
void
SpectreProbe::onSpecStore(Addr pc, InstSeqNum sn, Tick tick)
{
    SAB_LOG("[SAB][SPEC_STORE]   pc=0x%lx sn=%lu tick=%lu\n",
            pc, sn, tick);
}


// ======================
// BRANCH RESOLVE
// ======================
void
SpectreProbe::onBranchResolve(Addr pc,
                              InstSeqNum sn,
                              bool miss,
                              bool predTaken,
                              Tick tick,
                              bool isIndirect)
{
    SAB_LOG("[SAB][BR_RESOLVE]   pc=0x%lx sn=%lu miss=%d pred=%d tick=%lu br_indirect=%d\n",
            pc, sn, miss, predTaken, tick, isIndirect ? 1 : 0);
}


// ======================
// SQUASH EVENT
// ======================
void
SpectreProbe::onSquash(InstSeqNum sn)
{
    SAB_LOG("[SAB][SQUASH]       sn=%lu\n", sn);
}

void SpectreProbe::onROBDepth(unsigned depth, Tick tick)
{
    SAB_LOG("[SAB][ROB] depth=%u tick=%lu\n",
            depth, tick);
}

} // namespace o3
} // namespace gem5
