#include <stdio.h>
int main(void) {
	printf("%f\n", 9.9999995);      // rounding carry into integer part
	printf("%.0f\n", 0.5);          // round-to-even boundary
	printf("%.2f\n", -0.001);       // negative near-zero
	printf("%f\n", 0.0);
	printf("%f\n", -0.0);
	printf("%e\n", 999999.9);       // carry in scientific notation
	printf("%.3f\n", 1234567.891);
	printf("%g\n", 100000.0);       // boundary of g's e/f switch
	printf("%g\n", 1000000.0);
	printf("%g\n", 0.0001);
	printf("%g\n", 0.00001);
	printf("%.10f\n", 1.0/3.0);
	return 0;
}
