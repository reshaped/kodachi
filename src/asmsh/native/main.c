#include "asmsh_driver.h"

// asmsh_driver ends the run with its exit status, and never returns.
int main(int argc, char **argv)
{
    asmsh_driver(argc, argv);
    return 0;
}
