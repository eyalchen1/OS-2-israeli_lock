#ifndef SPINLOCK_H
#define SPINLOCK_H

// Mutual exclusion lock.
struct spinlock {
  uint locked;       // Is the lock held?

  // For debugging:
  char *name;        // Name of lock.
  struct cpu *cpu;   // The cpu holding the lock.
};

void acquire(struct spinlock*);
void release(struct spinlock*);
int holding(struct spinlock*);
void initlock(struct spinlock*, char*);

void push_off(void);
void pop_off(void);

#endif