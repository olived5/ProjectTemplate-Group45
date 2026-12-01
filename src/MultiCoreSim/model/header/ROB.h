#ifndef ROB_H
#define ROB_H

#include <deque>
#include <cstdint>
#include "MemTemplate.h"
#include <vector>

namespace ns3 { 

	class ROB {

	public:
		ROB(int ROB_max, int IPC);
		bool canAccept();
		void allocate(CpuFIFO::ReqMsg ins);
		void commit(uint64_t msgId);
		int retire();
		int step();
		
		

	private:
		int ROB_MAX;
		int IPC;
		std::vector<CpuFIFO::ReqMsg> rob_q;
	
	

};







}

#endif
