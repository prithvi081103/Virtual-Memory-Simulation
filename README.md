# Virtual Memory Simulator (Multi-Process with IPC)

This project is a demand-paged Virtual Memory Simulator written in C. It models how an operating system manages physical memory (RAM), translates logical addresses to physical addresses, and handles page faults using a Least Recently Used (LRU) algorithm.

To closely mirror a real operating system, the simulator is split into a decoupled **Client-Server architecture** utilizing POSIX Inter-Process Communication (IPC):
*   **OS Manager (`os_manager.c`)**: Acts as the kernel, managing shared physical memory, tracking Process Control Blocks (PCBs), and servicing memory access requests via First-Come, First-Served (FCFS) scheduling.
*   **Client Process (`client_process.c`)**: Acts as an independent user application, generating logical memory addresses and sending requests to the OS.

## System Architecture

1.  **POSIX Message Queues (`msgget`, `msgsnd`, `msgrcv`)**: Used to send lightweight `MemoryRequest` payloads (containing the PID and logical address) from the Client to the OS Manager.
2.  **System V Shared Memory (`shmget`, `shmat`)**: The physical RAM (Frames) is instantiated in a shared memory block, allowing the OS Manager to simulate hardware Memory Management Unit (MMU) behavior globally.
3.  **Page Replacement (LRU)**: When the 16 simulated physical frames fill up, the OS Manager evicts the oldest page based on access timestamps tracked within each client's isolated Page Table.

## Compilation and Execution

Both files need to be compiled independently.

### 1. Compile

```bash
gcc -o os_manager os_manager.c
gcc -o client_process client_process.c
```

### 2. Run the OS Manager (Background Server)

Start the OS Manager first so it can establish the IPC Shared Memory and Message Queue.

```bash
./os_manager &
```
*(You can also run this in a separate terminal window to view its logs cleanly).*

### 3. Run the Client Process (Workload)

Fire up the client simulator. It will automatically connect to the existing IPC channels, request memory pages to trigger Cache Hits and Page Faults, and eventually send a termination signal.

```bash
./client_process
```

## Expected Output

When the client runs, the `os_manager` will process the requests, translate the logical addresses (e.g. `2050 -> Page 2, Offset 2`), and log whether the page was retrieved from the Hard Drive (Page Fault) or was already sitting in a RAM Frame (Hit). 

Upon termination, the OS Manager will dump final metrics:
```text
[OS] Termination signal received from PID 12345.

--- Final Metrics ---
Process 12345 - Total Page Faults: 18
[OS] Shutdown complete. Resources freed.
```
