#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include "mmu.h"

#define MAX_CLIENTS 10

// Simulated CPU Clock to track LRU timestamps
unsigned long current_time = 0;
PCB process_table[MAX_CLIENTS];
int num_clients = 0;

// Function to get or create PCB for a client
PCB* get_process(int pid) {
    for (int i = 0; i < num_clients; i++) {
        if (process_table[i].pid == pid) {
            return &process_table[i];
        }
    }
    // Create new process
    if (num_clients < MAX_CLIENTS) {
        PCB* process = &process_table[num_clients++];
        process->pid = pid;
        process->page_fault_count = 0;
        for (int i = 0; i < NUM_PAGES; i++) {
            process->page_table[i].frame_number = -1;
            process->page_table[i].valid = false;
            process->page_table[i].last_access = 0;
        }
        printf("[OS] New client connected: PID %d\n", pid);
        return process;
    }
    return NULL;
}

int get_page_number(uint32_t logical_address) {
    return logical_address / PAGE_SIZE;
}

int get_offset(uint32_t logical_address) {
    return logical_address % PAGE_SIZE;
}

void handle_page_fault(PCB *process, int requested_page, Frame *physical_memory) {
    current_time++;              
    process->page_fault_count++; 

    int allocated_frame = -1;

    // Step 1: Scan physical memory for an empty frame
    for (int i = 0; i < NUM_FRAMES; i++) {
        if (physical_memory[i].is_free) {
            allocated_frame = i;
            break;
        }
    }

    // Step 2: Did we find a free frame?
    if (allocated_frame != -1) {
        physical_memory[allocated_frame].is_free = false;
        physical_memory[allocated_frame].allocated_to_pid = process->pid;
        physical_memory[allocated_frame].virtual_page_held = requested_page;

        process->page_table[requested_page].frame_number = allocated_frame;
        process->page_table[requested_page].valid = true;
        process->page_table[requested_page].last_access = current_time;

        printf("--> OS ACTION: Page %d fetched from Hard Drive and loaded into Frame %d.\n", requested_page, allocated_frame);
    } else {
        // Step 3: RAM is full! Execute LRU Replacement
        unsigned long oldest_time = 0xFFFFFFFFFFFFFFFF;
        int lru_frame = -1;
        int page_to_evict = -1;
        int evict_pid = -1;

        // Scan all physical frames to find the oldest page
        for (int i = 0; i < NUM_FRAMES; i++) {
            int v_page = physical_memory[i].virtual_page_held;
            int frame_pid = physical_memory[i].allocated_to_pid;
            
            // We need to look up the PCB of the process that owns this frame
            PCB* frame_owner = get_process(frame_pid);
            if (frame_owner != NULL && frame_owner->page_table[v_page].last_access < oldest_time) {
                oldest_time = frame_owner->page_table[v_page].last_access;
                lru_frame = i;
                page_to_evict = v_page;
                evict_pid = frame_pid;
            }
        }

        printf("--> OS ACTION: RAM IS FULL! Evicting Oldest Page %d (LRU) of PID %d from Frame %d.\n", page_to_evict, evict_pid, lru_frame);

        // Update the victim's page table
        PCB* frame_owner = get_process(evict_pid);
        if (frame_owner != NULL) {
            frame_owner->page_table[page_to_evict].valid = false;
            frame_owner->page_table[page_to_evict].frame_number = -1;
        }

        physical_memory[lru_frame].allocated_to_pid = process->pid;
        physical_memory[lru_frame].virtual_page_held = requested_page;

        process->page_table[requested_page].frame_number = lru_frame;
        process->page_table[requested_page].valid = true;
        process->page_table[requested_page].last_access = current_time;

        printf("--> OS ACTION: Page %d fetched and loaded into Frame %d.\n", requested_page, lru_frame);
    }
}

void access_memory(PCB *process, uint32_t logical_address, Frame *physical_memory) {
    int page_num = get_page_number(logical_address);
    int offset = get_offset(logical_address);

    printf("\n[Time: %lu] PID %d Requesting Logical Address: %u (Page %d, Offset %d)\n", current_time, process->pid, logical_address, page_num, offset);

    if (process->page_table[page_num].valid) {
        current_time++;
        process->page_table[page_num].last_access = current_time;
        printf("--> STATUS: SUCCESS! Page is already in RAM (Frame %d).\n", process->page_table[page_num].frame_number);
    } else {
        printf("--> STATUS: PAGE FAULT! The page is on the Hard Drive.\n");
        handle_page_fault(process, page_num, physical_memory);
    }
}

int main() {
    printf("--- Memory Manager (OS) Booting Up ---\n");

    // 1. Create Shared Memory
    size_t memory_size = sizeof(Frame) * NUM_FRAMES;
    int shmid = shmget(SHM_KEY, memory_size, IPC_CREAT | 0666);
    if (shmid < 0) {
        perror("shmget failed");
        exit(1);
    }
    printf("[OS] Shared Memory Segment Created. ID: %d\n", shmid);

    Frame *shared_physical_memory = (Frame *)shmat(shmid, NULL, 0);
    if (shared_physical_memory == (Frame *)-1) {
        perror("shmat failed");
        exit(1);
    }
    printf("[OS] Attached to Shared Memory successfully.\n");

    for (int i = 0; i < NUM_FRAMES; i++) {
        shared_physical_memory[i].frame_index = i;
        shared_physical_memory[i].is_free = true;
        shared_physical_memory[i].allocated_to_pid = -1;
        shared_physical_memory[i].virtual_page_held = -1;
    }
    printf("[OS] Physical Memory initialized with %d frames.\n", NUM_FRAMES);

    // 2. Create Message Queue
    int msgid = msgget(MSG_KEY, IPC_CREAT | 0666);
    if (msgid < 0) {
        perror("msgget failed");
        exit(1);
    }
    printf("[OS] Message Queue Created. ID: %d\n", msgid);

    printf("[OS] Waiting for client requests... (FCFS Scheduling)\n");

    MemoryRequest req;
    while (1) {
        if (msgrcv(msgid, &req, sizeof(MemoryRequest) - sizeof(long), 1, 0) == -1) {
            perror("msgrcv failed");
            break;
        }

        if (req.logical_address == 0xFFFFFFFF) {
            printf("\n[OS] Termination signal received from PID %d.\n", req.pid);
            break;
        }

        PCB* process = get_process(req.pid);
        if (process != NULL) {
            access_memory(process, req.logical_address, shared_physical_memory);
        } else {
            printf("[OS] Error: Could not allocate PCB for PID %d\n", req.pid);
        }
    }

    printf("\n--- Final Metrics ---\n");
    for (int i = 0; i < num_clients; i++) {
        printf("Process %d - Total Page Faults: %d\n", process_table[i].pid, process_table[i].page_fault_count);
    }

    // Cleanup
    shmdt(shared_physical_memory);
    shmctl(shmid, IPC_RMID, NULL);
    msgctl(msgid, IPC_RMID, NULL);
    printf("[OS] Shutdown complete. Resources freed.\n");

    return 0;
}