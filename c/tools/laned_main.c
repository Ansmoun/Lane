#include "lane/laned.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *conf = argc > 1 ? argv[1] : "/etc/lane/lane.toml";
    return laned_run(conf, NULL);
}
