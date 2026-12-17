/* The release publisher runs this against the real Windows ZIP with both versions of UPD_Extract.
 * A ZIP that passes unzip's CRC check can still fail in an installed launcher. */
#include "update.h"

int main(int argc, char **argv) {
    char err[256] = "";
    if (argc != 3) {
        fprintf(stderr, "usage: %s archive.zip destination\n", argv[0]);
        return 2;
    }
    if (UPD_Extract(argv[1], argv[2], err, sizeof(err))) return 0;
    fprintf(stderr, "%s: %s: %s\n", argv[0], argv[1], err);
    return 1;
}
