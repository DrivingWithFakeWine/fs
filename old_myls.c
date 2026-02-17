#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <dirent.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>



static off_t flen(const char *filename) {
    struct stat st;
    if (stat(filename, &st) < 0) {
        perror("stat()");
        exit(1);
    }
    return st.st_size;
}

void total(const struct stat *stat_buf, int st_size) {
    long long total = 0;
    int i = 0;
    for (i = 0; i < st_size; i++) {
        total += stat_buf[i].st_blocks;
    }
    printf("total   %lld\n", total);
    return;
}
// 返回权限值中第9位到buf中
void get_st_mode(const struct stat st, char *buf, int buf_size) {
    if (S_ISREG(st.st_mode)) {
        buf[0] = '-';
    } else if (S_ISDIR(st.st_mode)) {
        buf[0] = 'd';
    } else if (S_ISLNK(st.st_mode)) {
        buf[0] = 'l';
    } else if (S_ISCHR(st.st_mode)) {
        buf[0] = 'c';
    } else if (S_ISBLK(st.st_mode)) {
        buf[0] = 'b';
    } else if (S_ISFIFO(st.st_mode)) {
        buf[0] = 'p';
    } else if (S_ISSOCK(st.st_mode)) {
        buf[0] = 's';
    } else {
        fprintf(stderr, "not find this mode\n");
        exit(1);
    }

}
// 返回权限值中0-8位到buf中-rwx
void get_st_mode_owner(const struct stat st, char *buf, int buf_size) {
    if (S_IXUSR & st.st_mode) buf[3] = 'x';
    else buf[3] = '-';
    if (S_IWUSR & st.st_mode) buf[2] = 'w';
    else buf[2] = '-';
    if (S_IRUSR & st.st_mode) buf[1] = 'r';
    else buf[1] = '-';
    if (S_IXGRP & st.st_mode) buf[6] = 'x';
    else buf[6] = '-';
    if (S_IWGRP & st.st_mode) buf[5] = 'w';
    else buf[5] = '-';
    if (S_IRGRP & st.st_mode) buf[4] = 'r';
    else buf[4] = '-';
    if (S_IXOTH & st.st_mode) buf[9] = 'x';
    else buf[9] = '-';
    if (S_IWOTH & st.st_mode) buf[8] = 'w';
    else buf[8] = '-';
    if (S_IROTH & st.st_mode) buf[7] = 'r'; 
    else buf[7] = '-';
    return;

}

// 实现ls -a命令
int myls_all(char *buf) {
    DIR *dir;
    struct dirent *td;
    dir = opendir(buf);
    if (dir == NULL) {
        perror("opendir()");
        exit(1);
    }
    while (1) {
        td = readdir(dir);
        if (td == NULL) {
            printf("\n");
            break;
        }
        printf("%s  ", td->d_name);
    }
    closedir(dir);
    return 0;
}

int myls_l(char *buf) {
    size_t st_size;
    struct stat *stbuf;    // 用于指向一个stat数组，方便malloc
    struct stat tmpst;      // 临时stat用与接收dirent - > stat
    DIR *dir;
    struct dirent *td;
    dir = opendir(buf);
    if (dir == NULL) {
        perror("opendir()");
    }
    stbuf = NULL;
    st_size = 0;
    int ret;
    int count = 0;  // 记录文件个数
    char **d_name = NULL;       // 用于指向一个字符串数组，保存文件名称
    // 获取目录下所有文件dirent -> stat
    while (1) {
        td = readdir(dir);
        if (td == NULL) break;
        count++;
        if (stbuf == NULL || st_size == 0) {
            st_size = sizeof(struct stat);
            stbuf = malloc(st_size);
        } else {
            st_size += sizeof(struct stat);
            stbuf = realloc(stbuf, st_size);
        }
        // 把st.st_filename -> stat
        ret = lstat(td->d_name, &tmpst);
        if (ret < 0) {
            perror("stat()");
            exit(1);
        }
        stbuf[count-1] = tmpst;
        // 创造保存文件名的空间
        if (d_name == NULL) {
            d_name = malloc(count*sizeof(char *));
        } else {            
            d_name = realloc(d_name, count*sizeof(char *));
        }
        /*
        处理符号链接的事情先搁置了，我发现struct dirent里面有unsigned char d_type可以获得文件类型
        所以决定重写代码
            if (S_ISLNK(stbuf[count-1].st_mode)) {
            char temp_link_name_char[514];
            struct stat temp_stat;
            temp_stat = stat(td->d_name, &temp_stat);
            sprintf(temp_link_name_char, "%s -> %s", td->d_name, temp_stat.)
        }
        
        
        
        */
        d_name[count-1] = malloc(strlen(td->d_name)+1);
        // 保存文件名
        strcpy(d_name[count-1], td->d_name);
    }
    char power_buf[11] = {0};
    int i;
    long long total = 0;
    unsigned int links = 0;     // 接收硬链接数量
    struct passwd *tp_uid;
    struct group *tp_gid;
    blkcnt_t tp_blks;
    off_t tp_size;
    struct tm *t;       // 用于处理时间
    char time_str[64];
    int max_links_len = 0;
    int max_size_len = 0;
    char temp_len_buf[64];
    for (i = 0; i < count; i++) {
        tp_blks = stbuf[i].st_blocks;
        total += tp_blks;
        int l_len = sprintf(temp_len_buf, "%lu", stbuf[i].st_nlink);
        if (l_len > max_links_len) max_links_len = l_len;
        int s_len = sprintf(temp_len_buf, "%ld", stbuf[i].st_size);
        if (s_len > max_size_len) max_size_len = s_len;
    }
    printf("total %lld", total/2);  // ls -l中的total是以1k字节做单位
    i = 2;
    while (i < count) {
        get_st_mode(stbuf[i], power_buf, sizeof(power_buf));    // 获得权限值中的第0位
        get_st_mode_owner(stbuf[i], power_buf, sizeof(power_buf));
        links = stbuf[i].st_nlink;
        tp_uid = getpwuid(stbuf[i].st_uid);
        tp_gid = getgrgid(stbuf[i].st_uid);
        tp_size = stbuf[i].st_size;
        t = localtime(&stbuf[i].st_mtime);
        strftime(time_str, sizeof(time_str), "%b %d %H:%M", t);
        printf("\n%s %*u %s %s %*ld %s %s",
            power_buf, 
            max_links_len, links,  //动态对齐
            tp_uid->pw_name,
            tp_gid->gr_name,
            max_size_len, tp_size,  // 动态对齐
            time_str,
            d_name[i]);
        i++;
    }
    printf("\n");
    free(stbuf);
    free(d_name);
    closedir(dir);
    return 0;


}

int main (int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage:%s -<command>\n", argv[0]);
        exit(1);
    }
    char buf[256];
    memset(buf, '\0', sizeof(buf));
    if (getcwd(buf, sizeof(buf)) == NULL) {
        perror("getcwd()");
        exit(1);
    }
    int ret;
    struct stat st;
    ret = stat(buf, &st);
    if (ret == -1) {
        perror("stat()");
        exit(1);
    }
    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "This is not a dir\n");
        exit(1);
    }
    // 匹配命令
    if (strcmp("-a", argv[1]) == 0) {
        myls_all(buf);
    } else if (strcmp("-l", argv[1]) == 0) {
        myls_l(buf);
    }else {
        fprintf(stderr, "Usage:not find this command \"%s\"\n", argv[1]);
        exit(1);
    }
    exit(0);
}