#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int main (int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage:%s <file_name>\n", argv[0]);
        exit(1);
    }
    int fd;
    off_t ret;
    fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        perror("open()");
        exit(1);
    }
    ret = lseek(fd, 5ll*1024ll*1024ll*1024ll-1ll, SEEK_SET);
    if (ret < 0) {
        perror("lseek()");
        close(fd);
        exit(1);
    }
    ret = write(fd, "", 1);
    if (ret < 0) {
        perror("write()");
        close(fd);
        exit(1);
    }
    close(fd);
    exit(0);
}