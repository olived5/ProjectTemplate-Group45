#include "../header/ROB.h"

namespace n3 {

	ROB::ROB(int ROB_max, int IPC) {
		ROB_MAX = ROB_max;
		IPC = IPC;
	} 
	
	bool ROB::canAccept() {
	
	//want to check if size of queue is less than ROB CAP
		rob = (int)rob_q.size() < ROB_MAX; 
		return rob;
		}
	
	void ROB::allocate(cpuFIFO::ReqMsg ins) {
		//while rob is below capacity
		if (canAccept() == true) {
		
			ins.ready = false; //init ins to 0
			
			if (ins.type == CpuFIFO::COMPUTE) {
				ins.ready = true;
				}
			
		rob_q.push_back(ins);
		 }
		
		
		
		
			
		//if ROB at capacity do nothing
		if (canAccept() == false) {
			return;}
		
	
	}
	
	void ROB::commit(uint64_t msgId) { // commiting -> setting it ready for rt in order
		uint64_t i= 0;
		for (i; i < uint64_t(rob_q.size(); i++) { //iterate through the ROB instructions
		
		
		//incoming ins ID must match that off ins inside of ROB -> ready to commit -> waiting to rt
			if (rob_q[i].msgId == msgId) { 
				rob_q[i].ready = true;
				}
			
			}
	}
	
	//removes ins in-order -> only if ins is cm
	int ROB::retire() {
		uint64_t count = 0;
		uint64_t i=0;
		//can rt IPC per cycle
		for (i; i< IPC; I++) {
			if (rob_q.empty()) { //if ROB is NULL exit loop
				break;}
			if (!rob_q.empty()) { //else
			
				if (rob_q[0].ready != true) { // if entry of ROB is not cm -> break --> we cant rt 
					break;
					}
				rob_q.pop_front(); //pop out r[0] as per IPC value 
				count ++; // rt inss
					}
		
		}
	
	}
	
	int ROB::step(); {
		retire();
		}


}
