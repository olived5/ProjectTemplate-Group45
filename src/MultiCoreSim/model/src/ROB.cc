#include "../header/ROB.h"

namespace ns3 {

ROB::ROB(int maxEntries, int ipc) : ROB_MAX(maxEntries), IPC(ipc) {}

bool ROB::canAccept() const {
    return (int)rob_q.size() < ROB_MAX;
}

bool ROB::allocate(CpuFIFO::ReqMsg ins) {
    if (!canAccept()) return false;
    // compute instructions are "committed" the moment they enter the ROB;
    // loads/stores start not-ready (the caller commits them later)
    ins.ready = (ins.type == CpuFIFO::COMPUTE) ? 1 : 0;
    rob_q.push_back(ins);
    return true;
}

void ROB::commit(uint64_t msgId) {
    for (auto &e : rob_q) {
        if (e.msgId == msgId) { e.ready = 1; break; }
    }
}

int ROB::retire() {
    int count = 0;
    while (count < IPC && !rob_q.empty() && rob_q.front().ready) {
        rob_q.pop_front();
        count++;
    }
    return count;
}

int ROB::step() { return retire(); }

} // namespace ns3
