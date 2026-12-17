typedef struct S { int a; int b; int c[8]; } S;
extern S X[36];
int f( int n ) { return (X + n)->b; }
