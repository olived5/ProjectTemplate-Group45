/*
 * File  :      MCoreSimProjectXml.h
 * Author:      Salah Hessien
 * Email :      salahga@mcmaster.ca
 *
 * Created On February 16, 2020
 */

#include "../header/CpuCoreGenerator.h"

namespace ns3 {

    // override ns3 type
    TypeId CpuCoreGenerator::GetTypeId(void) {
        static TypeId tid = TypeId("ns3::CpuCoreGenerator")
               .SetParent<Object > ();
        return tid;
    }

    // The only constructor
    CpuCoreGenerator::CpuCoreGenerator(CpuFIFO* associatedCpuFIFO) {
        // default
        m_coreId         = 1;
        m_cpuCycle       = 1;
        m_bmFileName     = "trace_C0.trc";
        m_dt             = 1;
        m_clkSkew        = 0;
        m_cpuMemReq      = CpuFIFO::ReqMsg();
        m_cpuMemResp     = CpuFIFO::RespMsg();
        m_cpuFIFO        = associatedCpuFIFO;
        m_cpuReqDone     = false;
        m_newSampleRdy   = false;
        m_cpuCoreSimDone = false;
        m_logFileGenEnable = false;
        m_prevReqFinish    = true;
        m_prevReqFinishCycle = 0;
        m_prevReqArriveCycle = 0;
        m_cpuReqCnt      = 0;
        m_cpuRespCnt     = 0;
        m_number_of_OoO_requests = 1;
        m_rob = nullptr;
        m_lsq = nullptr;
        m_robSize = 64;
        m_lsqSize = 32;
        m_ipc     = 4;
        m_lineActive = false;
        m_computeRemaining = 0;
        m_retiredInsts = m_robFullStalls = m_lsqFullStalls = 0;
        m_forwardedLoads = m_numLoads = m_numStores = 0;
    }

    // We don't do any dynamic allocations
    CpuCoreGenerator::~CpuCoreGenerator() {
        delete m_rob;
        delete m_lsq;
    }

    void CpuCoreGenerator::SetROBParams(int robSize, int lsqSize, int ipc) {
        m_robSize = robSize;
        m_lsqSize = lsqSize;
        m_ipc     = ipc;
    }

    // set Benchmark file name
    void CpuCoreGenerator::SetBmFileName (std::string bmFileName) {
        m_bmFileName = bmFileName;
    }

    void CpuCoreGenerator::SetCpuTraceFile (std::string fileName) {
        m_cpuTraceFileName = fileName; 
    }

    void CpuCoreGenerator::SetCtrlsTraceFile (std::string fileName) {
        m_CtrlsTraceFileName = fileName;
    }

    // set CoreId
    void CpuCoreGenerator::SetCoreId (int coreId) {
      m_coreId = coreId;
    }

    // get core id
    int CpuCoreGenerator::GetCoreId () {
      return m_coreId;
    }

    // set dt
    void CpuCoreGenerator::SetDt (double dt) {
      m_dt = dt;
    }

    // get dt
    int CpuCoreGenerator::GetDt () {
      return m_dt;
    }

    // set clk skew
    void CpuCoreGenerator::SetClkSkew (double clkSkew) {
       m_clkSkew = clkSkew;
    }

    // get simulation done flag
    bool CpuCoreGenerator::GetCpuSimDoneFlag() {
      return m_cpuCoreSimDone;
    }

    void CpuCoreGenerator::SetLogFileGenEnable (bool logFileGenEnable ) {
      m_logFileGenEnable = logFileGenEnable;
    }

    void CpuCoreGenerator::SetOutOfOrderStages(int stages)
    {
      m_number_of_OoO_requests = stages;
      //std::cout<<"stages="<<m_number_of_OoO_requests<<std::endl;
    }
    
    // The init function starts the generator calling once very m_dt NanoSeconds.
    void CpuCoreGenerator::init() {
        m_bmTrace.open(m_bmFileName.c_str());
        delete m_rob; delete m_lsq;
        m_rob = new ROB(m_robSize, m_ipc);
        m_lsq = new LSQ(m_lsqSize, m_cpuFIFO, m_coreId);
        m_lsq->setMaxInFlight(m_number_of_OoO_requests);   // XML attribute OutOfOrderStages (default 1)
        Simulator::Schedule(NanoSeconds(m_clkSkew), &CpuCoreGenerator::Step, Ptr<CpuCoreGenerator > (this));
    }

    // Reads the next trace line: "<#compute> <addr> <R|W>".
    // Returns false at end of trace.
    bool CpuCoreGenerator::ReadNextTraceLine() {
        std::string fline;
        while (getline(m_bmTrace, fline)) {
            std::istringstream iss(fline);
            uint64_t nComp;
            std::string addrStr, typeStr;
            if (!(iss >> nComp >> addrStr >> typeStr)) continue;   // blank/bad line

            // addresses are decimal in the new traces; accept hex if it has 0x or a-f
            int base = 10;
            if (addrStr.find_first_of("xXabcdefABCDEF") != std::string::npos) base = 16;

            m_cpuMemReq = CpuFIFO::ReqMsg();
            m_cpuMemReq.addr      = (uint64_t) strtoull(addrStr.c_str(), NULL, base);
            m_cpuMemReq.type      = (typeStr[0] == 'R' || typeStr[0] == 'r') ? CpuFIFO::READ : CpuFIFO::WRITE;
            m_cpuMemReq.msgId     = IdGenerator::nextReqId();
            m_cpuMemReq.reqCoreId = m_coreId;
            m_cpuMemReq.ready     = 0;
            m_computeRemaining    = nComp;
            m_lineActive          = true;
            return true;
        }
        m_bmTrace.close();
        return false;
    }

    // Allocation stage: trace -> ROB (compute) / ROB + LSQ (load/store)
    void CpuCoreGenerator::ProcessTxBuf() {
        Logger::getLogger()->setClkCount(this->m_coreId, this->m_cpuCycle);

        if (m_cpuReqDone) return;

        if (!m_lineActive) {
            if (!ReadNextTraceLine()) { m_cpuReqDone = true; return; }
        }

        bool robStall = false, lsqStall = false;

        // 1) compute instructions: as many as the ROB has room for, continue next cycle
        while (m_computeRemaining > 0) {
            if (!m_rob->canAccept()) { robStall = true; break; }
            CpuFIFO::ReqMsg c = CpuFIFO::ReqMsg();
            c.type      = CpuFIFO::COMPUTE;
            c.addr      = 0;
            c.msgId     = IdGenerator::nextReqId();
            c.reqCoreId = m_coreId;
            m_rob->allocate(c);                 // ROB marks COMPUTE as ready
            m_computeRemaining--;
        }

        // 2) the memory instruction of this line (only after all its compute insts)
        if (m_computeRemaining == 0) {
            bool robOk = m_rob->canAccept();
            bool lsqOk = m_lsq->canAccept();
            if (robOk && lsqOk) {
                CpuFIFO::ReqMsg r = m_cpuMemReq;
                if (r.type == CpuFIFO::READ) {
                    m_numLoads++;
                    if (m_lsq->ldFwd(r.addr)) {            // store-to-load forwarding
                        m_rob->allocate(r);
                        m_rob->commit(r.msgId);            // load is ready immediately
                        r.ready = 1;
                        m_lsq->allocate(r);
                        m_forwardedLoads++;
                    } else {
                        m_rob->allocate(r);
                        m_lsq->allocate(r);                // ROB commit when data returns
                        m_cpuReqCnt++;
                    }
                } else {                                   // store
                    m_numStores++;
                    m_rob->allocate(r);
                    m_lsq->allocate(r);
                    m_rob->commit(r.msgId);                // stores commit at allocation
                    m_cpuReqCnt++;
                }
                m_lineActive = false;
                if (m_logFileGenEnable) {
                    std::cout << "Cpu " << m_coreId << " allocated ReqId = " << r.msgId
                              << " Addr = " << r.addr << " Type = " << r.type
                              << " @cycle " << m_cpuCycle << std::endl;
                }
            } else {
                if (!robOk) robStall = true;
                if (!lsqOk) lsqStall = true;
            }
        }
        if (robStall) m_robFullStalls++;
        if (lsqStall) m_lsqFullStalls++;
    } // void CpuCoreGenerator::ProcessTxBuf()

    // LSQ <-> cache, ROB retire, end-of-simulation check, scheduling
    void CpuCoreGenerator::ProcessRxBuf() {
        m_lsq->step(*m_rob, m_cpuCycle);          // rxFromCache, pushToCache, retire
        m_retiredInsts += m_rob->step();          // in-order retire, <= IPC

        // progress report (helps to tell a long run from a stuck one)
        if (m_cpuCycle % 200000 == 0) {
          std::cout << "Cpu " << m_coreId << " PROGRESS cycle=" << m_cpuCycle
                    << " retired=" << m_retiredInsts
                    << " rob=" << m_rob->size() << " lsq=" << m_lsq->size()
                    << " traceDone=" << m_cpuReqDone << std::endl;
          if (m_retiredInsts == m_lastProgressRetired) {      // nothing retired since last report
            std::cout << "PROGRESS  STUCK? txFIFO=" << m_cpuFIFO->m_txFIFO.GetQueueSize()
                      << " rxFIFO=" << m_cpuFIFO->m_rxFIFO.GetQueueSize();
            if (!m_rob->empty())
              std::cout << " ROBhead: msgId=" << m_rob->front().msgId << " type=" << m_rob->front().type
                        << " addr=" << m_rob->front().addr << " ready=" << m_rob->front().ready;
            std::cout << std::endl;
            if (!m_cpuFIFO->m_txFIFO.IsEmpty()) {
              CpuFIFO::ReqMsg f = m_cpuFIFO->m_txFIFO.GetFrontElement();
              std::cout << "PROGRESS  txFIFO front: msgId=" << f.msgId << " type=" << f.type << " addr=" << f.addr << std::endl;
            }
            m_lsq->dump();
          }
          m_lastProgressRetired = m_retiredInsts;
        }

        if (m_cpuReqDone && m_rob->empty() && m_lsq->empty()) {
          m_cpuCoreSimDone = true;
          Logger::getLogger()->traceEnd(this->m_coreId);
          std::cout << "Cpu " << m_coreId << " Simulation End @ processor cycle # " << m_cpuCycle << std::endl;
          std::cout << "Cpu " << m_coreId << " retired=" << m_retiredInsts
                    << " IPC=" << (double)m_retiredInsts / (double)m_cpuCycle
                    << " loads=" << m_numLoads << " stores=" << m_numStores
                    << " fwdLoads=" << m_forwardedLoads
                    << " robFullStallCycles=" << m_robFullStalls
                    << " lsqFullStallCycles=" << m_lsqFullStalls << std::endl;
        }
        else {
          Simulator::Schedule(NanoSeconds(m_dt), &CpuCoreGenerator::Step, Ptr<CpuCoreGenerator > (this));
          m_cpuCycle++;
        }
    } // CpuCoreGenerator::ProcessRxBuf()

    /**
     * Runs one mobility Step for the given vehicle generator.
     * This function is called each interval dt
     */
    void CpuCoreGenerator::Step(Ptr<CpuCoreGenerator> cpuCoreGenerator) {
        cpuCoreGenerator->ProcessTxBuf();
        cpuCoreGenerator->ProcessRxBuf();
    }
}
