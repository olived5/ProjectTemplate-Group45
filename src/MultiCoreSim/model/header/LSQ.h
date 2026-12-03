#ifndef LSQ_H
#define LSQ_H

#include <deque>
#include <cstdint>
#include "MemTemplate.h"
#include "ROB.h"

namespace ns3 {

class LSQ {
public:
    LSQ(int maxEntries, CpuFIFO* cpuFIFO, int coreId);

    bool   canAccept() const;
    bool   allocate(const CpuFIFO::ReqMsg &ins);   // false if LSQ is full
    bool   ldFwd(uint64_t addr) const;             // true if a pending store has this address
    bool   commit(uint64_t msgId);                 // cache answered: mark entry done; true if it was a load
    int    retire();                               // free ready loads and acknowledged stores; returns #freed
    void   pushToCache(uint64_t cpuCycle);         // oldest unsent cache request -> cpuFIFO.txFIFO
    void   rxFromCache(ROB &rob);                  // cpuFIFO.rxFIFO -> commit loads (and tell the ROB)
    void   step(ROB &rob, uint64_t cpuCycle);      // rxFromCache, pushToCache, retire

    size_t size()  const { return lsq_q.size(); }
    bool   empty() const { return lsq_q.empty(); }
    void   setMaxInFlight(int n) { m_maxInFlight = (n < 1) ? 1 : n; }
    void   dump() const;                           // debug: print every entry

private:
    struct Entry {
        CpuFIFO::ReqMsg req;
        bool sent;   // already pushed to txFIFO
        bool done;   // load: data returned. store: write acknowledged
    };
    int LSQ_MAX;
    CpuFIFO *m_cpuFIFO;
    int m_coreId;
    int m_maxInFlight = 1000000;   // max requests sent to the cache and not yet answered
    std::deque<Entry> lsq_q;
};

} // namespace ns3
#endif
