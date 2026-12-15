#include <stdio.h>
#include <stdlib.h>

int main()
{
    float* a = NULL;
    int n = 0;
    float x;
    float sum = 0;
    do
    {
        scanf("%f", &x);
        n++;
        a = realloc(a, n * sizeof(float));
        a[n-1] = x;
    } while(x != 0);
    for(int i = 0; i < n; i++)
    {
        sum += a[i];
    }
    printf("%0.2f\n", sum);
    free(a);
    return 0;
}