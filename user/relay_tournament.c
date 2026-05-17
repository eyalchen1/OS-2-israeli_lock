#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NUM_TEAMS 3
#define RUNNERS_PER_TEAM 5
#define TARGET_SCORE 30
#define TOTAL_RUNNERS (NUM_TEAMS * RUNNERS_PER_TEAM)

extern int israeli_create(int c);
extern int israeli_acquire(int lock_id);
extern int israeli_release(int lock_id);
extern int israeli_destroy(int lock_id);

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: relay_tournament <coefficient_c>\n");
        exit(1);
    }

    int c = atoi(argv[1]);
    int lock_id = israeli_create(c);
    if (lock_id < 0) {
        printf("Lock creation failed\n");
        exit(1);
    }

    // Two pipes: One for Child->Parent (scores), one for Parent->Child (ACKs)
    int c2p_pipe[2]; 
    int p2c_pipe[2];
    
    if (pipe(c2p_pipe) < 0 || pipe(p2c_pipe) < 0) {
        printf("Pipes failed\n");
        exit(1);
    }

    printf("Starting Synced Relay Race (Target: %d, Favoritism: %d)\n", TARGET_SCORE, c);
    printf("--------------------------------------------------\n");

    int runner_pids[TOTAL_RUNNERS];
    int pid_index = 0;

    for (int t = 0; t < NUM_TEAMS; t++) {
        for (int r = 0; r < RUNNERS_PER_TEAM; r++) {
            int pid = fork();
            if (pid < 0) {
                printf("Fork failed!\n");
                exit(1);
            }
            
            if (pid == 0) {
                // --- CHILD PROCESS ---
                close(c2p_pipe[0]); // Child doesn't read scores
                close(p2c_pipe[1]); // Child doesn't write ACKs
                setgid(t);

                while (1) {
                    israeli_acquire(lock_id);

                    // 1. Child prints safely
                    printf("Runner %d (Team %d) acquired the baton\n", getpid(), t);

                    // 2. Child sends score
                    unsigned char team_byte = (unsigned char)t;
                    write(c2p_pipe[1], &team_byte, 1);

                    // 3. Child WAITS for the parent to finish printing
                    char ack;
                    read(p2c_pipe[0], &ack, 1); 

                    // 4. Parent is done, child releases lock
                    israeli_release(lock_id);

                    sleep(1); 
                }
                exit(0); 
            } else {
                runner_pids[pid_index++] = pid;
            }
        }
    }

    // --- PARENT PROCESS ---
    close(c2p_pipe[1]); // Parent doesn't write scores
    close(p2c_pipe[0]); // Parent doesn't read ACKs

    int scores[NUM_TEAMS] = {0};
    int winning_team = -1;
    unsigned char scoring_team;

    // 1. Parent waits for a score
    while (read(c2p_pipe[0], &scoring_team, 1) > 0) {
        int t_id = (int)scoring_team;
        scores[t_id]++;
        
        // 2. Parent prints safely (child is paused holding the lock)
        printf(">> [SCORE] Team %d score = %d\n", t_id, scores[t_id]);

        // Check for winner
        if (scores[t_id] >= TARGET_SCORE) {
            winning_team = t_id;
            break; 
        }

        // 3. Parent tells the child it is safe to proceed
        char ack = 1;
        write(p2c_pipe[1], &ack, 1);
    }

    printf("\n>>> TEAM %d WINS THE RACE! <<<\n", winning_team);
    printf("Terminating remaining runners...\n");

    for (int i = 0; i < TOTAL_RUNNERS; i++) {
        kill(runner_pids[i]);
    }

    close(c2p_pipe[0]);
    close(p2c_pipe[1]);
    israeli_destroy(lock_id);

    while (wait(0) > 0);

    printf("--------------------------------------------------\n");
    printf("Race finished flawlessly.\n");
    exit(0);
}