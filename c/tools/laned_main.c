#include "lane/laned.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    const char *conf = argc > 1 ? argv[1] : "/etc/lane/lane.toml";
    FILE *pf = fopen("/tmp/laned.pid", "w");
    if (pf) {
        fprintf(pf, "%d\n", (int)getpid());
        fclose(pf);
    }
    int rc = laned_run(conf, NULL);
    remove("/tmp/laned.pid");
    return rc;
}
