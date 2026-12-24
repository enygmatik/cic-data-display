#ifndef HOST_TEST
#error "Build for the CIC with the headers of the engine reader"
#endif
#define N57_DIAG 71
#define N57_ENGINE 1
enum { N57_RPM = 0, N57_COOLANT = 1, N57_OIL = 2, N57_MAP = 3, N57_BARO = 4, N57_IAT = 9, N57_EGT = 12 };
