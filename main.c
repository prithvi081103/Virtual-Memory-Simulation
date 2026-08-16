#include <stdio.h>
#include <stdlib.h>
#include "mmu.h"

// Function to extract the Page Number from a 32-bit logical address
int get_page_number(uint32_t logical_address)
{
    // Integer division by PAGE_SIZE shifts the bits right,
    // dropping the offset
    // logical_address / 1024 is actually executed as logical_address >> 10
    //(shifting the bits right 10 times).
    return logical_address / PAGE_SIZE;
}

// Function to extract the Offset from a 32-bit logical address
int get_offset(uint32_t logical_address)
{
    // Modulo by PAGE_SIZE keeps only the remainder (the lowest bits)
    // logical_address % 1024 is actually executed as logical_address & 1023
    // (masking everything except the last 10 bits).
    return logical_address % PAGE_SIZE;
}

// Our global physical RAM (The "Desk")
Frame physical_memory[NUM_FRAMES];

// Simulated CPU Clock to track LRU timestamps
unsigned long current_time = 0;

// Forward declaration so access_memory knows this function exists
void handle_page_fault(PCB *process, int requested_page);

// Function to set up a brand new, empty physical memory
void initialize_memory()
{
    for (int i = 0; i < NUM_FRAMES; i++)
    {
        physical_memory[i].frame_index = i;
        physical_memory[i].is_free = true; // All frames start empty
        physical_memory[i].allocated_to_pid = -1;
        physical_memory[i].virtual_page_held = -1;
    }
}

// Function to set up a new program (PCB) and clear its page table
// This function simulates the OS launching a new application
//(like opening Google Chrome).
void initialize_process(PCB *process, int pid)
{
    process->pid = pid;
    process->page_fault_count = 0;

    for (int i = 0; i < NUM_PAGES; i++)
    {
        process->page_table[i].frame_number = -1;
        process->page_table[i].valid = false; // Everything starts on the hard drive!
        process->page_table[i].last_access = 0;
    }
}

// Function to simulate the CPU requesting memory
void access_memory(PCB *process, uint32_t logical_address)
{
    int page_num = get_page_number(logical_address);
    int offset = get_offset(logical_address);

    printf("\n[Time: %lu] Requesting Logical Address: %u (Page %d, Offset %d)\n", current_time, logical_address, page_num, offset);

    // Check the Page Table
    if (process->page_table[page_num].valid)
    {
        // HIT! The page is in RAM.
        current_time++;                                           // Clock ticks forward
        process->page_table[page_num].last_access = current_time; // Update stopwatch for LRU

        printf("--> STATUS: SUCCESS! Page is already in RAM (Frame %d).\n", process->page_table[page_num].frame_number);
    }
    else
    {
        // MISS! Page Fault.
        printf("--> STATUS: PAGE FAULT! The page is on the Hard Drive.\n");
        handle_page_fault(process, page_num);
    }
}

// Function to handle a page fault
void handle_page_fault(PCB *process, int requested_page)
{
    current_time++;              // The clock ticks forward
    process->page_fault_count++; // Increment the error metric

    int allocated_frame = -1;

    // Step 1: Scan physical memory for an empty frame
    for (int i = 0; i < NUM_FRAMES; i++)
    {
        if (physical_memory[i].is_free)
        {
            allocated_frame = i;
            break;
        }
    }

    // Step 2: Did we find a free frame?
    if (allocated_frame != -1)
    {
        // Claim the physical frame
        physical_memory[allocated_frame].is_free = false;
        physical_memory[allocated_frame].allocated_to_pid = process->pid;
        physical_memory[allocated_frame].virtual_page_held = requested_page;

        // Update the Process's Page Table
        process->page_table[requested_page].frame_number = allocated_frame;
        process->page_table[requested_page].valid = true;
        process->page_table[requested_page].last_access = current_time;

        printf("--> OS ACTION: Page %d fetched from Hard Drive and loaded into Frame %d.\n", requested_page, allocated_frame);
    }
    // Step 3: RAM is full! Execute LRU Replacement
    else
    {
        // Start with an artificially high time
        unsigned long oldest_time = 0xFFFFFFFFFFFFFFFF;
        int lru_frame = -1;
        int page_to_evict = -1;

        // Scan all physical frames to find the oldest page
        for (int i = 0; i < NUM_FRAMES; i++)
        {
            int v_page = physical_memory[i].virtual_page_held;

            // Check this page's stopwatch in the page table
            if (process->page_table[v_page].last_access < oldest_time)
            {
                oldest_time = process->page_table[v_page].last_access;
                lru_frame = i;
                page_to_evict = v_page;
            }
        }

        printf("--> OS ACTION: RAM IS FULL! Evicting Oldest Page %d (LRU) from Frame %d.\n", page_to_evict, lru_frame);

        // Evict the old page (Update Page Table to say it's back on the Hard Drive)
        process->page_table[page_to_evict].valid = false;
        process->page_table[page_to_evict].frame_number = -1;

        // Load the new page into the newly freed frame
        physical_memory[lru_frame].virtual_page_held = requested_page;

        process->page_table[requested_page].frame_number = lru_frame;
        process->page_table[requested_page].valid = true;
        process->page_table[requested_page].last_access = current_time;

        printf("--> OS ACTION: Page %d fetched and loaded into Frame %d.\n", requested_page, lru_frame);
    }
}

int main()
{
    printf("Virtual Memory Simulator Initialized!\n\n");

    // 1. Boot up the "Hardware"
    initialize_memory();
    printf("Physical Memory initialized with %d frames.\n", NUM_FRAMES);

    // 2. Launch a "Program"
    PCB my_program;
    initialize_process(&my_program, 1001);
    printf("Process %d started.\n\n", my_program.pid);

    // 3. Test memory accesses
    printf("--- Phase 1: Testing Memory Hits and Misses ---\n");
    // First time asking for 2050 (Should Fault)
    access_memory(&my_program, 2050);

    // Second time asking for 2050 (Should hit RAM instantly)
    access_memory(&my_program, 2050);

    // 4. Overload the RAM to test memory constraints
    printf("\n--- Phase 2: Overloading RAM ---\n");
    // We only have 16 frames. Let's ask for 18 different pages!
    for (int i = 0; i < 18; i++)
    {
        // Multiply by PAGE_SIZE to ensure each request falls into a new page
        uint32_t address = i * PAGE_SIZE;
        access_memory(&my_program, address);
    }

    // Print final metrics
    printf("\n--- Final Metrics ---\n");
    printf("Total Page Faults: %d\n", my_program.page_fault_count);

    return 0;
}