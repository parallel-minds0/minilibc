#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cmp_int(const void *a, const void *b)
{
	return *(const int *)a - *(const int *)b;
}

int main(int argc, char **argv)
{
	printf("hello from minilibc, argc=%d\n", argc);

	char *s = malloc(64);
	strcpy(s, "dynamic string via malloc");
	printf("string: %s (len=%zu)\n", s, strlen(s));
	free(s);

	printf("float: %f  sci: %e  gen: %g\n", 3.14159265, 12345.6789, 0.0001234);
	printf("padded: [%08.3f] [%-10d|] [%+d]\n", 3.14159, 42, 7);

	int arr[] = {5, 3, 8, 1, 9, 2};
	qsort(arr, 6, sizeof(int), cmp_int);
	printf("sorted:");
	for (int i = 0; i < 6; i++) printf(" %d", arr[i]);
	printf("\n");

	FILE *f = fopen("/tmp/minilibc_test.txt", "w");
	fprintf(f, "line one\nline two %d\n", 99);
	fclose(f);

	f = fopen("/tmp/minilibc_test.txt", "r");
	char line[128];
	while (fgets(line, sizeof(line), f))
		printf("read back: %s", line);
	fclose(f);

	printf("hex: %#x oct: %#o ptr: %p\n", 255, 8, (void*)0x1234);

	return 0;
}
