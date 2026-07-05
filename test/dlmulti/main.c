extern int dep_double(int x);
int use_dep(int x) { return dep_double(x) + 1; }
