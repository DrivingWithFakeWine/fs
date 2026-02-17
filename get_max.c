#include <stdio.h>
#include <stdlib.h>

int get_max(unsigned int a, unsigned int b) {
    int diff = a-b;

    int k = (diff >> 31);


    unsigned int max = a & (~k) | b & k;
    return max;
}

int main (int argc, char **argv) {
    unsigned a, b;
    a = 66;
    b = 108;
    printf("%u\n", get_max(a, b));
    exit(0);
}