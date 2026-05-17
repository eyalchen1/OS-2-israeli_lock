#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"
#include "israeli_lock.h"

struct israeli_lock israeli_locks[NISLOCKS];

// Make sure your kernel PRNG is accessible here
extern uint lcg_rand(void);

void israeli_lock_init(void)
{
    for(int i = 0; i < NISLOCKS; i++) {
        israeli_locks[i].id = i;
        israeli_locks[i].active = 0; 
        israeli_locks[i].owner = 0;
        israeli_locks[i].qsize = 0;
        initlock(&israeli_locks[i].lock, "israeli_lock");
    }
}

int israeli_create(int favoritism)
{
    if(favoritism < 0 || favoritism > 100){
        return -1;
    }

    for(int i = 0; i < NISLOCKS; i++) {
        acquire(&israeli_locks[i].lock);

        if(israeli_locks[i].active == 0) { 
            israeli_locks[i].active = 1;     // Mark lock slot as allocated
            israeli_locks[i].favoritism = favoritism;
            israeli_locks[i].qsize = 0;
            israeli_locks[i].owner = 0;      // Unlocked initially
            
            release(&israeli_locks[i].lock);
            return israeli_locks[i].id;
        }

        release(&israeli_locks[i].lock);
    }
    return -1;
}

int israeli_destroy(int id)
{
    if(id < 0 || id >= NISLOCKS)
        return -1;

    struct israeli_lock *lk = &israeli_locks[id];

    acquire(&lk->lock);

    if(!lk->active) {
        release(&lk->lock);
        return -1;
    }

    // Invalidate the lock
    lk->active = 0;
    lk->owner = 0;
    lk->qsize = 0;

    release(&lk->lock);
    return 0;
}

int israeli_acquire(int id)
{
    if(id < 0 || id >= NISLOCKS) return -1;

    struct israeli_lock *lk = &israeli_locks[id];
    struct proc *p = myproc();

    acquire(&lk->lock);

    // If lock is completely free and nobody is waiting, grab it directly
    if(lk->owner == 0 && lk->qsize == 0) {
        lk->owner = p;
        release(&lk->lock);
        return 0;
    }

    // Otherwise, we must join the queue (do not bypass it)
    if(lk->qsize >= 16) {
        // Handle queue overflow safely (though prompt assumes max 16)
        release(&lk->lock);
        return -1; 
    }

    lk->queue[lk->qsize++] = p;

    // Wait until the releaser specifically makes us the owner
    while(lk->owner != p) {
        // Sleep on our own process pointer to allow targeted wakeups
        sleep(p, &lk->lock); 
    }

    release(&lk->lock);
    return 0;
}

int israeli_release(int id)
{
    if(id < 0 || id >= NISLOCKS) return -1;

    struct israeli_lock *lk = &israeli_locks[id];
    struct proc *p = myproc();

    acquire(&lk->lock);

    // Only the owner can release it (or check if it's actually held)
    if(lk->owner != p) {
        release(&lk->lock);
        return -1;
    }

    // If no one is waiting in the queue, just free the lock
    if(lk->qsize == 0) {
        lk->owner = 0;
        release(&lk->lock);
        return 0;
    }

    // --- FAVORITISM LOGIC ---
    int my_gid = p->gid;
    int chosen_idx = 0; // Default to 0 (FIFO)

    // Search for a process with the same GID
    for(int i = 0; i < lk->qsize; i++) {
        if(lk->queue[i]->gid == my_gid) {
            // Found one! Roll the dice.
            if((sys_lcg_rand_caller() % 100) < lk->favoritism) {
                chosen_idx = i;
            }
            break; // Stop at the earliest one in the queue
        }
    }

    struct proc *next_owner = lk->queue[chosen_idx];

    // Remove the chosen process from the queue by shifting elements left
    for(int i = chosen_idx; i < lk->qsize - 1; i++) {
        lk->queue[i] = lk->queue[i + 1];
    }
    lk->qsize--;

    // Targeted hand-off: make them the owner and wake ONLY them up
    lk->owner = next_owner;
    wakeup(next_owner);

    release(&lk->lock);
    return 0;
}