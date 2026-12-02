#ifndef ROB_H
#define ROB_H

#include <deque>
#include <cstdint>
#include "MemTemplate.h"

namespace ns3 {

class ROB {
public:
    ROB(int maxEntries, int ipc);
    bool   canAccept() const;
    bool   allocate(CpuFIFO::ReqMsg ins);  // false if ROB is full
    void   commit(uint64_t msgId);         // mark ready (can happen out of order)
    int    retire();                       // in-order, at most IPC per call; returns #retired
    int    step();                         // called every cycle
    size_t size()  const { return rob_q.size(); }
    bool   empty() const { return rob_q.empty(); }
    const CpuFIFO::ReqMsg& front() const { return rob_q.front(); }

private:
    int ROB_MAX;
    int IPC;
    std::deque<CpuFIFO::ReqMsg> rob_q;
};

} // namespace ns3
#endif
