#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/msg.h>
#include "mmu.h"

int main() {
    printf("--- Client Process Starting ---\n");
    int pid = getpid();

    // 1. Locate the existing Shared Memory Segment
    size_t memory_size = sizeof(Frame) * NUM_FRAMES;
    int shmid = shmget(SHM_KEY, memory_size, 0666);
    if (shmid < 0) {
        perror("Client: shmget failed (Is the OS Manager running?)");
        exit(1);
    }
    printf("[Client] Found Shared Memory Segment. ID: %d\n", shmid);

    Frame *shared_physical_memory = (Frame *)shmat(shmid, NULL, 0);
    if (shared_physical_memory == (Frame *)-1) {
        perror("Client: shmat failed");
        exit(1);
    }
    printf("[Client] Attached to Shared Memory successfully.\n");

    // 2. Locate the existing Message Queue
    int msgid = msgget(MSG_KEY, 0666);
    if (msgid < 0) {
        perror("Client: msgget failed (Is the OS Manager running?)");
        exit(1);
    }
    printf("[Client] Connected to Message Queue. ID: %d\n\n", msgid);

    // 3. Send memory requests to OS Manager
    printf("--- Phase 1: Testing Memory Hits and Misses ---\n");
    
    MemoryRequest req;
    req.mtype = 1;
    req.pid = pid;

    // First time asking for 2050 (Should Fault)
    req.logical_address = 2050;
    msgsnd(msgid, &req, sizeof(MemoryRequest) - sizeof(long), 0);
    usleep(100000); // Small delay to let OS print first

    // Second time asking for 2050 (Should hit RAM instantly)
    req.logical_address = 2050;
    msgsnd(msgid, &req, sizeof(MemoryRequest) - sizeof(long), 0);
    usleep(100000);

    // 4. Overload the RAM to test memory constraints
    printf("\n--- Phase 2: Overloading RAM ---\n");
    for (int i = 0; i < 18; i++) {
        req.logical_address = i * PAGE_SIZE;
        msgsnd(msgid, &req, sizeof(MemoryRequest) - sizeof(long), 0);
        usleep(100000); // 100ms delay to keep OS output orderly
    }

    // 5. Send termination signal
    printf("\n[Client] Sending termination signal...\n");
    req.logical_address = 0xFFFFFFFF;
    msgsnd(msgid, &req, sizeof(MemoryRequest) - sizeof(long), 0);

    // Detach from shared memory
    shmdt(shared_physical_memory);
    printf("[Client] Detached and exiting.\n");

    return 0;
}