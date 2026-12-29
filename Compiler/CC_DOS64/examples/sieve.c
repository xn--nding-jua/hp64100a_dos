/* Prime numbers up to 16000, with timing */
#include <stdio.h>
#include <string.h>
#include <dos64.h>

#define MAX 16000
char flags[MAX + 1];

int main(void)
{
    unsigned i, k, count = 0, t = ticks();

    memset(flags, 1, sizeof flags);
    for (i = 2; i <= MAX; i++) {
        if (!flags[i])
            continue;
        count++;
        for (k = i + i; k <= MAX; k += i)
            flags[k] = 0;
    }
    t = ticks() - t;
    printf("%u prime numbers up to %u, %u.%02u seconds\n", count, MAX, t / 50, t % 50 * 2);
    return 0;
}
