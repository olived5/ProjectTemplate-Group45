#include "../header/LSQ.h"
#include "../header/Logger.h"
#include <iostream>

namespace ns3 {

LSQ::LSQ(int maxEntries, CpuFIFO *cpuFIFO, int coreId)
    : LSQ_MAX(maxEntries), m_cpuFIFO(cpuFIFO), m_coreId(coreId) {}

bool LSQ::canAccept() const {
    return (int)lsq_q.size() < LSQ_MAX;
}

bool LSQ::allocate(const CpuFIFO::ReqMsg &ins) {
    if (!canAccept()) return false;
    Entry e;
    e.req = ins;
    e.req.ready = (ins.type == CpuFIFO::WRITE) || ins.ready;
    e.sent = false;
    e.done = false;
    lsq_q.push_back(e);
    return true;
}

// youngest -> oldest search for a store to the same address
bool LSQ::ldFwd(uint64_t addr) const {
    for (auto it = lsq_q.rbegin(); it != lsq_q.rend(); ++it) {
        if (it->req.type == CpuFIFO::WRITE && it->req.addr == addr) return true;
    }
    return false;
}

bool LSQ::commit(uint64_t msgId) {
    for (auto &e : lsq_q) {
        if (e.req.msgId == msgId) {
            e.done = true;
            e.req.ready = 1;
            return e.req.type == CpuFIFO::READ;
        }
    }
    std::cout << "LSQ (core " << m_coreId << "): response for unknown msgId " << msgId << std::endl;
    return false;
}

int LSQ::retire() {
    int freed = 0;
    for (auto it = lsq_q.begin(); it != lsq_q.end();) {
        if (it->req.type == CpuFIFO::READ ? it->req.ready : it->done) { it = lsq_q.erase(it); freed++; }
        else ++it;
    }
    return freed;
}

void LSQ::pushToCache(uint64_t cpuCycle) {
    if (m_cpuFIFO->m_txFIFO.IsFull()) return;
    int inFlight = 0;
    for (const auto &e : lsq_q) if (e.sent && !e.done) inFlight++;
    if (inFlight >= m_maxInFlight) return;      // the cache can only handle so many pending requests
    for (auto &e : lsq_q) {
        if (!e.sent && !(e.req.type == CpuFIFO::READ && e.req.ready)) {
            e.req.cycle = cpuCycle;
            e.req.fifoInserionCycle = cpuCycle;
            m_cpuFIFO->m_txFIFO.InsertElement(e.req);
            Logger::getLogger()->addRequest(m_coreId, e.req);
            e.sent = true;
            break;                       // one request per cycle
        }
    }
}

void LSQ::rxFromCache(ROB &rob) {
    if (m_cpuFIFO->m_rxFIFO.IsEmpty()) return;
    CpuFIFO::RespMsg resp = m_cpuFIFO->m_rxFIFO.GetFrontElement();
    m_cpuFIFO->m_rxFIFO.PopElement();
    Logger::getLogger()->updateRequest(resp.msgId, Logger::EntryId::CPU_RX_CHECKPOINT);
    if (commit(resp.msgId)) {            // it was a load -> ROB entry becomes ready
        rob.commit(resp.msgId);
    }
}

void LSQ::dump() const {
    for (const auto &e : lsq_q) {
        std::cout << "PROGRESS   LSQ entry msgId=" << e.req.msgId
                  << " type=" << (e.req.type == CpuFIFO::READ ? "R" : "W")
                  << " addr=" << e.req.addr
                  << " sent=" << e.sent << " done=" << e.done << std::endl;
    }
}

void LSQ::step(ROB &rob, uint64_t cpuCycle) {
    rxFromCache(rob);
    pushToCache(cpuCycle);
    retire();
}

} // namespace ns3
