#include "kernel/types.h"
#include "user/user.h"

void
test_sequence(uint seed, int iterations)
{
    printf("Testing with seed %d:\n", seed);
    lcg_srand(seed);
    for (int i = 0; i < iterations; i++) {
        // שימוש ב-%d במקום %u
        printf("  [%d]: %d\n", i + 1, lcg_rand());
    }
}

int main(int argc, char* argv[]){
    printf("--- Starting PRNG Test ---\n\n");

    // בדיקה 1: בדיקת רצף ראשון
    test_sequence(42, 5);

    printf("\n--- Resetting seed to 42 (should see the same sequence) ---\n");
    // בדיקה 2: דטרמיניסטיות - אם נשים אותו Seed, נקבל אותם מספרים בדיוק
    test_sequence(42, 5);

    printf("\n--- Changing seed to 100 (should see a different sequence) ---\n");
    // בדיקה 3: שינוי ה-Seed
    test_sequence(100, 5);

    printf("\n--- Concurrent-like test (Manual) ---\n");
    printf("Note: If you run this in the background (&) and start another instance,\n");
    printf("the spinlock you implemented should prevent the state from being corrupted.\n");

    exit(0);
}