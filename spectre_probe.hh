#ifndef __CPU_O3_SPECTRE_PROBE_HH__
#define __CPU_O3_SPECTRE_PROBE_HH__

#include "base/types.hh"

namespace gem5
{

namespace o3
{

using InstSeqNum = uint64_t;

class SpectreProbe
{
  private:
    static SpectreProbe* instance;

  public:

    static SpectreProbe* get()
    {
        if (!instance)
            instance = new SpectreProbe();
        return instance;
    }

    void onFetch(Addr pc, InstSeqNum sn, Tick tick);
    void onSpecLoad(Addr pc, InstSeqNum sn, Tick tick, bool cacheMiss = false);
    void onSpecStore(Addr pc, InstSeqNum sn, Tick tick);
    void onBranchResolve(Addr pc, InstSeqNum sn,
                         bool miss, bool predTaken, Tick tick,
                         bool isIndirect = false);
    void onSquash(InstSeqNum sn);
    void onROBDepth(unsigned depth, Tick tick);
};

} // namespace o3
} // namespace gem5

#endif