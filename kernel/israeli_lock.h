#ifndef ISRAELI_LOCK_H
#define ISRAELI_LOCK_H

#include "spinlock.h"

#define NISLOCKS 64

struct proc;

struct israeli_lock {
    int id;
    int active;            // 1 if created/allocated, 0 if free
    int favoritism;        // 0-100 probability
    
    struct proc *owner;    // The process currently holding the lock
    
    struct proc *queue[16]; // Fixed-size queue of waiting processes
    int qsize;             // Number of processes currently in the queue
    
    struct spinlock lock;  // Protects this structure
};

int israeli_create(int);
int israeli_acquire(int);
int israeli_release(int);
int israeli_destroy(int);

#endif