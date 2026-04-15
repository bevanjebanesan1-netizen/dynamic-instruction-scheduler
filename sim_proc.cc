#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <vector> 
#include <cinttypes>
#include <inttypes.h>
#include <algorithm>
#include <string> 
#include "sim_proc.h"


using namespace std;

struct instruction {
    uint64_t sequence_number; 
    uint64_t pc;
    int op_type;
    int dest;
    int src1;
    int src2;
    
    uint64_t fetch_first_cycle; 
    uint64_t decode_first_cycle; 
    uint64_t rename_first_cycle;
    uint64_t register_read_first_cycle;
    uint64_t execute_first_cycle;
    uint64_t dispatch_first_cycle;
    uint64_t issue_first_cycle;
    uint64_t writeback_first_cycle;
    uint64_t retire_first_cycle;

    uint64_t fetch_duration;
    uint64_t decode_duration;
    uint64_t rename_duration;   
    uint64_t register_read_duration;
    uint64_t dispatch_duration;
    uint64_t issue_duration;
    uint64_t execute_duration;
    uint64_t writeback_duration;
    uint64_t retire_duration;

    uint64_t time_in_EX; 
    uint64_t remaining_EX; 

    int Rtag_src1;              
    int Rtag_src2;              
    int Old_Rtag_dest;
    int ROB_tag;
};
typedef struct instruction instruction_t;

struct RMT_entry {
    int Rtag;   
    bool ValidBit; 
};

struct ROB_entry {
    instruction_t inst;      
    int Dest_Reg;            
    bool ReadyBit;
};

vector<instruction_t> fetch_bundle; 
vector<instruction_t> decode_bundle;
vector<instruction_t> register_read_bundle; 
vector<instruction_t> dispatch_bundle; 
vector<instruction_t> issue_queue;    
vector<instruction_t> execute_stage;   
vector<instruction_t> writeback_stage; 

RMT_entry RMT[67]; 
vector<ROB_entry> ROB;       

uint64_t H = 0;
uint64_t T = 0;
uint64_t ROB_count = 0;
uint64_t overall_counter = 0;       
uint64_t cycle_count = 0;           
uint64_t RETIRE_finalcount = 0;

proc_params params;              
FILE *FP_global = NULL;          
int empty_trace = 0;             

int Fetch();
int Advance_Cycle();
int Retire();
int Writeback();
int Execute();
int Issue_Queue(); 
int Dispatch(); 
int Register_Read(); 
int Rename();
int Decode();

bool is_older_instruction(instruction_t* a, instruction_t* b) {
    return a->sequence_number < b->sequence_number;
}

int Fetch() {
    if (empty_trace) {
        return 1;
    }

    if (!fetch_bundle.empty()) {
        return 1;
    }
    
    for (int i = 0; i < params.width; ++i) {
        uint64_t pc_temp;
        int op_type_temp, dest_temp, src1_temp, src2_temp;
        
        if (fscanf(FP_global, "%lx %d %d %d %d", 
                    &pc_temp, &op_type_temp, &dest_temp, &src1_temp, &src2_temp) == EOF) {
            empty_trace = 1; 
            break; 
        }
        
        instruction_t NEW_INSTRUCTION;

        NEW_INSTRUCTION.fetch_first_cycle = cycle_count;
        NEW_INSTRUCTION.fetch_duration = 1; 
        NEW_INSTRUCTION.decode_first_cycle = cycle_count + 1; 
        NEW_INSTRUCTION.decode_duration = 0; 
        NEW_INSTRUCTION.rename_first_cycle = 0;
        NEW_INSTRUCTION.rename_duration = 0;
        NEW_INSTRUCTION.register_read_first_cycle = 0;
        NEW_INSTRUCTION.register_read_duration = 0;
        NEW_INSTRUCTION.dispatch_first_cycle = 0;
        NEW_INSTRUCTION.dispatch_duration = 0;
        NEW_INSTRUCTION.issue_first_cycle = 0;
        NEW_INSTRUCTION.issue_duration = 0;
        NEW_INSTRUCTION.time_in_EX = 0;
        NEW_INSTRUCTION.remaining_EX = 0;
        NEW_INSTRUCTION.execute_first_cycle = 0;
        NEW_INSTRUCTION.execute_duration = 0;
        NEW_INSTRUCTION.writeback_first_cycle = 0;
        NEW_INSTRUCTION.writeback_duration = 0;
        NEW_INSTRUCTION.retire_first_cycle = 0;
        NEW_INSTRUCTION.retire_duration = 0;

        NEW_INSTRUCTION.sequence_number = overall_counter;
        NEW_INSTRUCTION.pc = pc_temp;
        NEW_INSTRUCTION.op_type = op_type_temp;
        NEW_INSTRUCTION.dest = dest_temp;
        NEW_INSTRUCTION.src1 = src1_temp;
        NEW_INSTRUCTION.src2 = src2_temp;
        
        NEW_INSTRUCTION.Rtag_src1 = -1;
        NEW_INSTRUCTION.Rtag_src2 = -1;
        NEW_INSTRUCTION.Old_Rtag_dest = -1;
        NEW_INSTRUCTION.ROB_tag = -1; 
        
        fetch_bundle.push_back(NEW_INSTRUCTION);
        overall_counter++; 
    }

    return 1;
}

int Decode() {
    if (!decode_bundle.empty()) {
        return 1;
    }
    
    if (fetch_bundle.empty()) {
        return 1;
    }
    
    for (int i = 0; i < fetch_bundle.size(); ++i) {
        instruction_t moved_instruction = fetch_bundle[i];
        moved_instruction.decode_duration = cycle_count - moved_instruction.decode_first_cycle + 1;
        moved_instruction.rename_first_cycle = cycle_count + 1;
        moved_instruction.rename_duration = 0;
        decode_bundle.push_back(moved_instruction);
    }
    fetch_bundle.clear();

    return 1;
}

int Rename() {
    if (!register_read_bundle.empty()) { 
        return 1;
    }
    
    if (decode_bundle.empty()) {
        return 1;
    }

    uint64_t empty_rob_entries = (params.rob_size - ROB_count);

    if (empty_rob_entries < decode_bundle.size()) {
        return 1; 
    }

    vector<instruction_t> renamed_bundle;
    uint64_t bundle_size = decode_bundle.size();
    
    for (int i = 0; i < bundle_size; ++i) {
        instruction_t inst = decode_bundle[i];
        
        uint64_t rob_index = T;
        inst.ROB_tag = rob_index; 

        int r_src1 = inst.src1;
        if (r_src1 != -1) {
            inst.Rtag_src1 = RMT[r_src1].ValidBit ? RMT[r_src1].Rtag : -1;
            if (inst.Rtag_src1 != -1 && ROB[inst.Rtag_src1].ReadyBit) {
                inst.Rtag_src1 = -1;
            }
        } else { 
            inst.Rtag_src1 = -1; 
        }

        int r_src2 = inst.src2;
        if (r_src2 != -1) {
            inst.Rtag_src2 = RMT[r_src2].ValidBit ? RMT[r_src2].Rtag : -1;
            if (inst.Rtag_src2 != -1 && ROB[inst.Rtag_src2].ReadyBit) {
                inst.Rtag_src2 = -1;
            }
        } else { 
            inst.Rtag_src2 = -1; 
        }

        int r_dest = inst.dest;
        if (r_dest != -1) {
            inst.Old_Rtag_dest = RMT[r_dest].Rtag;
            RMT[r_dest].Rtag = rob_index;
            RMT[r_dest].ValidBit = true;
        } else {
            inst.Old_Rtag_dest = -1;
        }
        
        inst.rename_duration = cycle_count - inst.rename_first_cycle + 1;
        inst.register_read_first_cycle = cycle_count + 1;
        inst.register_read_duration = 0;
        
        ROB[rob_index].inst = inst;
        ROB[rob_index].Dest_Reg = r_dest;
        ROB[rob_index].ReadyBit = false;
        
        renamed_bundle.push_back(inst);
        
        T = (T + 1) % params.rob_size;
        ROB_count++;
    }

    for (int i = 0; i < decode_bundle.size(); ++i) {
        register_read_bundle.push_back(renamed_bundle[i]);
    }
    decode_bundle.clear();

    return 1;
}

int Register_Read() {
    if (!dispatch_bundle.empty()) {
        return 1;
    }
    
    if (register_read_bundle.empty()) {
        return 1;
    }
    
    for (int i = 0; i < register_read_bundle.size(); ++i) {
        instruction_t moved_instruction = register_read_bundle[i];
        
        if (moved_instruction.Rtag_src1 != -1 && ROB[moved_instruction.Rtag_src1].ReadyBit) {
            moved_instruction.Rtag_src1 = -1;
        }
        if (moved_instruction.Rtag_src2 != -1 && ROB[moved_instruction.Rtag_src2].ReadyBit) {
            moved_instruction.Rtag_src2 = -1;
        }
        
        moved_instruction.register_read_duration = cycle_count - moved_instruction.register_read_first_cycle + 1;
        moved_instruction.dispatch_first_cycle = cycle_count + 1;
        moved_instruction.dispatch_duration = 0;
        
        dispatch_bundle.push_back(moved_instruction);
    }
    register_read_bundle.clear();

    return 1;
}

int Dispatch() { 
    if (dispatch_bundle.empty()) {
        return 1;
    }
    
    uint64_t bundle_size = dispatch_bundle.size(); 
    uint64_t instructions_in_IQ = issue_queue.size();
    uint64_t empty_iq_entries = params.iq_size - instructions_in_IQ;
    
    if (empty_iq_entries < bundle_size) {
        return 1; 
    }

    for (int i = 0; i < bundle_size; ++i) {
        instruction_t moved_instruction = dispatch_bundle[i];
        
        if (moved_instruction.Rtag_src1 != -1 && ROB[moved_instruction.Rtag_src1].ReadyBit) {
            moved_instruction.Rtag_src1 = -1;
        }
        if (moved_instruction.Rtag_src2 != -1 && ROB[moved_instruction.Rtag_src2].ReadyBit) {
            moved_instruction.Rtag_src2 = -1;
        }
        
        moved_instruction.dispatch_duration = cycle_count - moved_instruction.dispatch_first_cycle + 1;
        moved_instruction.issue_first_cycle = cycle_count + 1;
        moved_instruction.issue_duration = 0;
        
        issue_queue.push_back(moved_instruction);
    }
    dispatch_bundle.clear();

    return 1; 
}

int Issue_Queue() {
    if (issue_queue.empty()) {
        return 1;
    }

    vector<instruction_t*> ready_instructions;
    
    for (int i = 0; i < issue_queue.size(); ++i) {
        instruction_t& inst = issue_queue[i]; 
        
        if (inst.Rtag_src1 == -1 && inst.Rtag_src2 == -1) {
            ready_instructions.push_back(&inst);
        }
    }
    
    sort(ready_instructions.begin(), ready_instructions.end(), is_older_instruction);

    uint64_t issued_count = 0;
    vector<uint64_t> issued_sequence_number;
    
    for (int i = 0; i < params.width && i < ready_instructions.size(); ++i) {
        instruction_t* inst_ptr = ready_instructions[i];
        
        if (inst_ptr->op_type == 0) {
            inst_ptr->time_in_EX = 1;
        } else if (inst_ptr->op_type == 1) {
            inst_ptr->time_in_EX = 2;
        } else {
            inst_ptr->time_in_EX = 5;
        }
        inst_ptr->remaining_EX = inst_ptr->time_in_EX;
        
        inst_ptr->issue_duration = cycle_count - inst_ptr->issue_first_cycle + 1;
        inst_ptr->execute_first_cycle = cycle_count + 1;
        inst_ptr->execute_duration = 0;
        
        execute_stage.push_back(*inst_ptr);
        issued_sequence_number.push_back(inst_ptr->sequence_number);
        issued_count++;
    }

    if (issued_count > 0) {
        for (int i = issue_queue.size() - 1; i >= 0; i--) {
            bool should_remove_this = false;
            
            for (int j = 0; j < issued_sequence_number.size(); j++) {
                if (issue_queue[i].sequence_number == issued_sequence_number[j]) {
                    should_remove_this = true;
                    break;
                }
            }

            if (should_remove_this) {
                issue_queue.erase(issue_queue.begin() + i); 
            }
        }
    }

    return 1;
}

int Execute() {
    if (execute_stage.empty()) {
        return 1;
    }

    for (int i = 0; i < execute_stage.size(); ++i) {
        if (execute_stage[i].execute_first_cycle > cycle_count) {
            continue;
        }
        
        execute_stage[i].execute_duration++;
        execute_stage[i].remaining_EX--;
    }

    vector<uint64_t> completed_sequence_number;
    uint64_t completed_count = 0;

    for (int i = 0; i < execute_stage.size(); ++i) {
        if (execute_stage[i].remaining_EX == 0) {
            instruction_t completed_inst = execute_stage[i];
            int ROB_INDEX = completed_inst.ROB_tag;

            // WAKEUP LOGIC
            if (completed_inst.dest != -1 && ROB_INDEX != -1) {
                for (int j = 0; j < issue_queue.size(); ++j) {
                    if (issue_queue[j].Rtag_src1 == ROB_INDEX) { 
                        issue_queue[j].Rtag_src1 = -1;  
                    }
                    if (issue_queue[j].Rtag_src2 == ROB_INDEX) { 
                        issue_queue[j].Rtag_src2 = -1;  
                    }
                }

                for (int j = 0; j < dispatch_bundle.size(); ++j) {
                    if (dispatch_bundle[j].Rtag_src1 == ROB_INDEX) { 
                        dispatch_bundle[j].Rtag_src1 = -1; 
                    }
                    if (dispatch_bundle[j].Rtag_src2 == ROB_INDEX) { 
                        dispatch_bundle[j].Rtag_src2 = -1; 
                    }
                }

                for (int j = 0; j < register_read_bundle.size(); ++j) {
                    if (register_read_bundle[j].Rtag_src1 == ROB_INDEX) { 
                        register_read_bundle[j].Rtag_src1 = -1; 
                    }
                    if (register_read_bundle[j].Rtag_src2 == ROB_INDEX) { 
                        register_read_bundle[j].Rtag_src2 = -1; 
                    }
                }
            }
            
            completed_inst.writeback_first_cycle = cycle_count + 1;
            completed_inst.writeback_duration = 0;
            
            writeback_stage.push_back(completed_inst);
            completed_sequence_number.push_back(completed_inst.sequence_number);
            completed_count++;
        }
    }

    if (completed_count > 0) {
        for (int i = execute_stage.size() - 1; i >= 0; i--) {
            bool should_remove_this = false;
            
            for (int j = 0; j < completed_sequence_number.size(); j++) {
                if (execute_stage[i].sequence_number == completed_sequence_number[j]) {
                    should_remove_this = true;
                    break;
                }
            }

            if (should_remove_this) {
                execute_stage.erase(execute_stage.begin() + i); 
            }
        }
    }

    return 1;
}

int Writeback() {
    if (writeback_stage.empty()) {
        return 1;
    }

    for (int i = writeback_stage.size() - 1; i >= 0; i--) {
        if (writeback_stage[i].writeback_first_cycle > cycle_count) {
            continue;
        }
        
        instruction_t completed_inst = writeback_stage[i];
        int ROB_INDEX = completed_inst.ROB_tag;
        
        completed_inst.writeback_duration = 1;
        
        if (ROB_INDEX != -1) {
            ROB[ROB_INDEX].inst = completed_inst;
            ROB[ROB_INDEX].ReadyBit = true;
        }
        
        writeback_stage.erase(writeback_stage.begin() + i);
    }

    return 1;
}

int Retire() {
    for (int i = 0; i < params.width; ++i) {
        if (ROB_count == 0 || !ROB[H].ReadyBit) {
            break; 
        }
        
        ROB_entry retired_entry = ROB[H];
        instruction_t &I = retired_entry.inst;

        I.retire_first_cycle = I.writeback_first_cycle + I.writeback_duration;
        I.retire_duration = cycle_count - I.retire_first_cycle + 1;

        cout << I.sequence_number << " fu{" << I.op_type << "} src{" << I.src1 << "," << I.src2 
             << "} dst{" << I.dest << "} FE{" << I.fetch_first_cycle << "," << I.fetch_duration
             << "} DE{" << I.decode_first_cycle << "," << I.decode_duration
             << "} RN{" << I.rename_first_cycle << "," << I.rename_duration
             << "} RR{" << I.register_read_first_cycle << "," << I.register_read_duration
             << "} DI{" << I.dispatch_first_cycle << "," << I.dispatch_duration
             << "} IS{" << I.issue_first_cycle << "," << I.issue_duration
             << "} EX{" << I.execute_first_cycle << "," << I.execute_duration
             << "} WB{" << I.writeback_first_cycle << "," << I.writeback_duration
             << "} RT{" << I.retire_first_cycle << "," << I.retire_duration << "}\n";
        
        int destination_register = retired_entry.Dest_Reg;
        
        if (destination_register != -1) {
            int this_instructions_ROB_tag = retired_entry.inst.ROB_tag;

            if (RMT[destination_register].ValidBit && 
                RMT[destination_register].Rtag == this_instructions_ROB_tag) {
                RMT[destination_register].ValidBit = false;
                RMT[destination_register].Rtag = -1;
            }
        }

        H = (H + 1) % params.rob_size;
        if (ROB_count > 0) ROB_count--;
        
        RETIRE_finalcount++;
    }
    
    return 1;
}

int Advance_Cycle() {
    Retire();           
    Writeback();        
    Execute();          
    Issue_Queue();      
    Dispatch();         
    Register_Read();    
    Rename();           
    Decode();           
    Fetch();    

    cycle_count++;
    
    if (empty_trace &&
        fetch_bundle.empty() && decode_bundle.empty() && register_read_bundle.empty() &&
        dispatch_bundle.empty() && issue_queue.empty() && execute_stage.empty() &&
        writeback_stage.empty() && ROB_count == 0) {
        return 0;
    }

    return 1;
}

int main (int argc, char* argv[])
{
    FILE *FP;
    char *trace_file;
    
    if (argc != 5)
    {
        printf("Error: Wrong number of inputs:%d\n", argc-1);
        exit(EXIT_FAILURE);
    }
    
    params.rob_size = strtoul(argv[1], NULL, 10);
    params.iq_size = strtoul(argv[2], NULL, 10);
    params.width = strtoul(argv[3], NULL, 10);
    trace_file = argv[4];

    FP = fopen(trace_file, "r");
    if(FP == NULL)
    {
        printf("Error: Unable to open file %s\n", trace_file);
        exit(EXIT_FAILURE);
    }

    FP_global = FP;
    ROB.resize(params.rob_size); 

    for (int i = 0; i < 67; ++i) {
        RMT[i].Rtag = -1; 
        RMT[i].ValidBit = false; 
    }

    do {
    } while (Advance_Cycle());

    double ipc = (double)RETIRE_finalcount / (double)cycle_count;

    cout << "# === Simulator Command =========\n";
    cout << "# ./sim " << params.rob_size << " " << params.iq_size << " " 
         << params.width << " " << trace_file << "\n";
    cout << "# === Processor Configuration ===\n";
    cout << "# ROB_SIZE = " << params.rob_size << "\n";
    cout << "# IQ_SIZE  = " << params.iq_size << "\n";
    cout << "# WIDTH    = " << params.width << "\n";
    cout << "# === Simulation Results ========\n";
    cout << "# Dynamic Instruction Count    = " << RETIRE_finalcount << "\n";
    cout << "# Cycles                       = " << cycle_count << "\n";
    cout << "# Instructions Per Cycle (IPC) = " << fixed;
    cout.precision(2);
    cout << ipc << "\n";

    return 0;
}