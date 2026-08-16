#include <stdint.h>
#include <stdbool.h>
#include <sys/ipc.h> // Added for IPC keys
#include <sys/shm.h> // Added for Shared Memory
#include <sys/msg.h> // Added for Message Queues

// Define our system constraints
#define PAGE_SIZE 1024
#define NUM_PAGES 64
#define NUM_FRAMES 16

// IPC Keys so both programs can find the same memory
#define SHM_KEY 0x1234 // A unique hex key for our shared memory block
#define MSG_KEY 0x5678 // A unique hex key for our message queue

// Message structure for Message Queue
typedef struct {
    long mtype;               // Message type (must be > 0)
    int pid;                  // Client Process ID
    uint32_t logical_address; // Requested logical address
} MemoryRequest;

/*
 * 1. Page Table Entry (PTE)
 * This is a single line in the OS's "cheat sheet". It maps a virtual page
 * to a physical frame.
 */
typedef struct
{
    int frame_number;          // Which physical frame this page is sitting in (-1 if none)
    bool valid;                // 1 if currently in RAM, 0 if on the Hard Drive (causes Page Fault)
    unsigned long last_access; // Timestamp/counter for the LRU (Least Recently Used) algorithm
} PageTableEntry;

/*
 * 2. Physical Frame
 * Represents a single slot on our "desk" (Physical RAM).
 */
typedef struct
{
    int frame_index;       // The physical index of this frame (0 to NUM_FRAMES - 1)
    bool is_free;          // 1 if empty, 0 if currently holding a page
    int allocated_to_pid;  // Which process currently owns this frame (-1 if empty)
    int virtual_page_held; // Which specific page of that process is stored here
} Frame;

/*
 * 3. Process Control Block (PCB)
 * Represents a running program. Every program gets its own private Page Table.
 */
typedef struct
{
    int pid;                              // Process ID
    PageTableEntry page_table[NUM_PAGES]; // The process's private memory map
    int page_fault_count;                 // Metric tracking: how many times it had to fetch from disk
} PCB;