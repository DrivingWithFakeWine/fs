#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <time.h>
#include <pwd.h>
#include <grp.h>

struct MyFile {
    char *name;     // 文件名
    struct stat st;     //文件的所有属性
    char *link_target;  //符号链接所指向的文件名，不是符号链接则为NULL
};

void myls_a(DIR *cur_dir);
void myls_i(DIR *cur_dir);      
void myls_n(DIR *cur_dir);
void myls_l(DIR *cur_dir);
int compare(const void *a, const void *b);      // 回调函数
void calc_adaptive_grid(struct MyFile *files, size_t count, int cols, int *col_widths);     // 列动态对齐算法
void mode_to_string(const struct stat st, char *buf);       // 8进制权限->英语字符
void stat_time(const struct stat st, char *buf, int buf_size);    // 时间函数
int Readlink(const char *pathname, char *buf, size_t bufsiz);   //新的readlink
/*
    实现功能
    ls -a:输出当前目录下所有的文件名称，包括隐藏名称
    ls -a <path_name>: 输出<path_name>路径的所有文件名称，包括隐藏文件名称------ "."是当前目录的硬链接，
                        ".."是上一级目录的硬链接。
    ls -i:输出当前目录下 非 . 和 .. 的所有文件的inode 和 文件名
    ls -i <path_name>: 路径的

    ls -l:                                                          
drink@DESKTOP-6FUJ823:~/apue_study$ ls -l                           
total 16                                 所有文件所占blocks之后，但文件的一个块是512B，而total的块是1kB位单位
drwxr-xr-x 1 drink drink  4096 Feb 11 15:54 fs                  mode_t    st_mode;        /* File type and mode  
drwxr-xr-x 1 drink drink  4096 Feb  5 17:30 io                  nlink_t   st_nlink;       /* Number of hard links  
-rwxr-xr-x 1 drink drink 15960 Jan 31 17:57 test                drink -> uid_t st_uid;   /* User ID of owner
-rw-r--r-- 1 drink drink   162 Jan 31 17:57 test.c              drink -> gid_t st_gid;   /* Group ID of owner
    ls -l <path_name>:指定路径下                                 off_t     st_size;        /* Total size, in bytes
    ls -n: 除drink drink 换成 number以外，其余都一样              struct timespec st_mtim;  /* Time of last modification
                                                                dirent.d_name 得到文件名

*/

int main (int argc, char **argv) {
    if (argc < 2) {     // 输入格式不满足时，报错
        fprintf(stderr, "Usage:%s \"-command\" or %s \"-command\" + <path_name>\n", argv[0], argv[0]);
        exit(1);
    }
    char path_name[256] = {0};  // 用于输入的文件路径
    if (argc == 2) {    // 如果没有第三个参数，则默认是查当前目录内容
        strcpy(path_name, ".");
    } else if (argc == 3) {
        strcpy(path_name, argv[2]);
    } else {
        fprintf(stderr, "Usage:%s \"-command\" or %s \"-command\" + <path_name>\n", argv[0], argv[0]);
        exit(1);
    }

    /*
        获得路径:
        1.相对路径：lstat(".", );可以获得.的或者 .. 的stat结构体
        DIR = opendir(".", )获得当前目录文件        如果path_name 不是目录，则会报错
        readdir("DIR", )遍历目录下文件名            
        2.绝对路径：char *getcwd(char *buf, size_t size);把当前目录的绝对路径放到buf中
    */ 
    int ret;    // 接收返回值
    struct MyFile cur_dir_mf;  //当前目录的结构体信息
    //初始化
    cur_dir_mf.name = NULL;
    cur_dir_mf.link_target = NULL;
    DIR *cur_dir;           // 目录描述符
    int fd;                 // 文件描述符

    ret = lstat(path_name, &cur_dir_mf.st);
    // 出错处理
    if (ret < 0) {
        perror("lstat()");
        exit(1);
    }
    // 判断文件类型
    if (!S_ISDIR(cur_dir_mf.st.st_mode)) { // 如果不是dir文件，则标记为非目录文件
        fd = open(path_name, O_RDONLY);
        if (fd < 0) {
            perror("open()");
            fprintf(stderr, "ls: cannot access '%s': Not a directory\n", path_name);
            exit(1);
        }
    } else {
        cur_dir = opendir(path_name);   // 打开目录文件
        if (cur_dir == NULL) {
            perror("opendir()");
            fprintf(stderr, "ls: cannot access '%s': Not a directory\n", path_name);
            exit(1);            
        }
    }
    
    // 分析命令
    // -a
    if (strcmp(argv[1], "-a") == 0 && S_ISDIR(cur_dir_mf.st.st_mode)) {     //如果是dir文件
        myls_a(cur_dir);                // 主要执行函数
    } else if (strcmp(argv[1], "-a") == 0) {                      // 如果是非dir文件
        printf("%s\n", path_name);
    }
    // -i
    else if (strcmp(argv[1], "-i") == 0 && S_ISDIR(cur_dir_mf.st.st_mode)) {
        myls_i(cur_dir);                // 主要执行函数
    } else if (strcmp(argv[1], "-i") == 0) {
        printf("%llu %s", (unsigned long long)cur_dir_mf.st.st_ino, path_name);
    }
    // -n
    else if (strcmp(argv[1], "-n") == 0 && S_ISDIR(cur_dir_mf.st.st_mode)) {
        if (chdir(path_name) < 0 ) {    // 切目录
            perror("chdir()");
            closedir(cur_dir);
            exit(1);
        }
        myls_n(cur_dir);            // 主要执行函数
        
    } else if (strcmp(argv[1], "-n") == 0) {
        char mode_buf[11] = {0};
        char time_buf[64] = {0};
        mode_to_string(cur_dir_mf.st, mode_buf);
        stat_time(cur_dir_mf.st, time_buf, 64);
        printf("%s %lu %d %d %ld %s %s\n",
                mode_buf,
                cur_dir_mf.st.st_nlink,
                cur_dir_mf.st.st_uid,
                cur_dir_mf.st.st_gid,
                cur_dir_mf.st.st_size,
                time_buf,
                path_name);  
    }
    // -l
    else if (strcmp(argv[1], "-l") == 0 && S_ISDIR(cur_dir_mf.st.st_mode)) {
        if (chdir(path_name) < 0 ) {    // 切目录
            perror("chdir()");
            closedir(cur_dir);
            exit(1);
        }        
        myls_l(cur_dir);
    } else if (strcmp(argv[1], "-l") == 0) {
        char mode_buf[11] = {0};
        char time_buf[64] = {0};
        struct passwd *tp_uid;      // 用于输出 文件所在用户
        struct group *tp_gid;       // 用于输出 文件所在组名        
        mode_to_string(cur_dir_mf.st, mode_buf);
        stat_time(cur_dir_mf.st, time_buf, 64);
        tp_uid = getpwuid(cur_dir_mf.st.st_uid);
        if (tp_uid == NULL) {
            perror("getpwuid()");
            close(fd);
            exit(1);
        }
        tp_gid = getgrgid(cur_dir_mf.st.st_gid);
        if (tp_gid == NULL) {
            perror("getpwuid()");
            close(fd);
            exit(1);
        }
        printf("%s %lu %s %s %ld %s %s\n",
                mode_buf,
                cur_dir_mf.st.st_nlink,
                tp_uid->pw_name,
                tp_gid->gr_name,
                cur_dir_mf.st.st_size,
                time_buf,
                path_name);        
    } else {
        fprintf(stderr, "Usage:not find this command");
    }
    if (S_ISDIR(cur_dir_mf.st.st_mode)) closedir(cur_dir);  // 关闭目录文件
    else close(fd);          // 关闭非目录文件
    printf("success to end\n");
    exit(0);
}

// 实现ls -a
void myls_a(DIR *cur_dir) {
    struct dirent *tmp_dir;
    while (1) {
        tmp_dir = readdir(cur_dir);
        if (tmp_dir == NULL) break;
        printf("%s  ", tmp_dir->d_name);
    }
    printf("\n");
    return;
}

// 实现ls -i
/*
           struct dirent {
               ino_t          d_ino;       /* Inode number 
               off_t          d_off;       /* Not an offset; see below 
               unsigned short d_reclen;    /* Length of this record 
               unsigned char  d_type;      /* Type of file; not supported
                                              by all filesystem types 
               char           d_name[256]; /* Null-terminated filename 
           };

*/
void myls_i(DIR *cur_dir) {
    struct dirent *tmp_dir;
    // 结构体初始化
    size_t myfiles_size = 16;
    struct MyFile *myfiles = malloc(sizeof(struct MyFile) * myfiles_size);
    if (myfiles == NULL) {
        perror("malloc error");
        exit(1);
    }
    // 把所有内存清零，这样指针默认就是 NULL，st 里的数值也是 0
    memset(myfiles, 0, sizeof(struct MyFile) * myfiles_size);
    size_t count = 0;
    while (1) {
        tmp_dir = readdir(cur_dir);
        if (tmp_dir == NULL) break;
        myfiles[count].st.st_ino = tmp_dir->d_ino;      //保存inode
        myfiles[count].name = strdup(tmp_dir->d_name);  //保存name
        count++;
        if (count >= myfiles_size) {
            myfiles_size += 16; 
            myfiles = realloc(myfiles, sizeof(struct MyFile) * myfiles_size);
        }
    }
    printf("保存成功\n");
    // 排序
    qsort(myfiles, count, sizeof(struct MyFile), compare);
    printf("排序成功\n");
    int cols = 5;
    int *col_widths = calloc(cols, sizeof(int));
    calc_adaptive_grid(myfiles, count, cols, col_widths);   //按列动态自适应对齐算法 
    for (int i = 0, j = 0; i < count; i++) {
        if (strcmp(myfiles[i].name, ".") == 0 ||
            strcmp(myfiles[i].name, "..") == 0) continue;

        printf("%-llu %-*s  ", (unsigned long long)myfiles[i].st.st_ino,
                col_widths[i%5], myfiles[i].name);
        if ((++j)%5 == 0) printf("\n");           // 每输出5个文件，换行一次        
    }
    printf("\n");
    for (int i = 0; i < count; i++) {
        free(myfiles[i].name);
        free(myfiles[i].link_target);
    }
    free(myfiles);
    free(col_widths);
    return;
}

// 实现ls -n
void myls_n(DIR *cur_dir) {
    struct dirent *tmp_dir;
    // 结构体初始化
    size_t myfiles_size = 16;
    struct MyFile *myfiles = malloc(sizeof(struct MyFile) * myfiles_size);
    if (myfiles == NULL) {
        perror("malloc error");
        exit(1);
    }
    // 把所有内存清零，这样指针默认就是 NULL，st 里的数值也是 0
    memset(myfiles, 0, sizeof(struct MyFile) * myfiles_size);
    size_t count = 0;
    // 获得dir里面的所有文件名称
    while (1) {
        tmp_dir = readdir(cur_dir);
        if (tmp_dir == NULL) break;

        myfiles[count].name = strdup(tmp_dir->d_name);  //保存name
        count++;
        if (count >= myfiles_size) {
            myfiles_size += 16; 
            myfiles = realloc(myfiles, sizeof(struct MyFile) * myfiles_size);
        }
    }
    // 根据文件名->stat
    int ret = 0;
    off_t total = 0;    // 顺便获得 total
    // 下面3个参数--------动态对齐
    int max_links_len = 0;      //顺便获得所有文件中,一个文件最大链接数
    int max_size_len = 0;       //顺便获得，所有文件中，最大的size;
    char temp_len_buf[64] = {0};    //用于接收 数字变成字符      
    for (int i = 0; i < count; i++) {
        ret = lstat(myfiles[i].name, &myfiles[i].st);
        if (ret < 0) {
            perror("lstat()");
            free(myfiles);
            return;
        }
        total += myfiles[i].st.st_blocks;
        // 这4段是用来实现-------------动态对齐
        int l_len = sprintf(temp_len_buf, "%lu", myfiles[i].st.st_nlink);
        if (l_len > max_links_len) max_links_len = l_len;
        int s_len = sprintf(temp_len_buf, "%ld", myfiles[i].st.st_size);
        if (s_len > max_size_len) max_size_len = s_len;
    }
    printf("total %lu", total/2);
    for (int i = 0; i < count; i++) {
        if (strcmp(myfiles[i].name, ".") == 0 || strcmp(myfiles[i].name, "..") == 0) continue;
        char mode_buf[11] = {0};
        char time_buf[64] = {0};
        char file_name_buf[512] = {0};      // 用于输出的文件名
        mode_to_string(myfiles[i].st, mode_buf);
        stat_time(myfiles[i].st, time_buf, 64); 
        if (mode_buf[0] == 'l') {
            char link_name_buf[256];
            if (Readlink(myfiles[i].name, link_name_buf, sizeof(link_name_buf)) != -1)
                sprintf(file_name_buf, "%s -> %s", myfiles[i].name, link_name_buf);
            else {
                free(myfiles);
                return;
            }
        } else {
            sprintf(file_name_buf, "%s", myfiles[i].name);
        }    
        
        printf("\n%s %*lu %d %d %*ld %s %s",
                mode_buf,
                max_links_len, myfiles[i].st.st_nlink,
                myfiles[i].st.st_uid,
                myfiles[i].st.st_gid,
                max_size_len, myfiles[i].st.st_size,
                time_buf,
                file_name_buf);            
    }
    printf("\n保存成功\n");
}

// myls -l 和-n的区别在于：
/*
    struct passwd *tp_uid;
    struct group *tp_gid;
    tp_uid = getpwuid(stbuf[i].st_uid);
    tp_gid = getgrgid(stbuf[i].st_gid);
*/
void myls_l(DIR *cur_dir) {
    struct dirent *tmp_dir;
    // 结构体初始化
    size_t myfiles_size = 16;
    struct MyFile *myfiles = malloc(sizeof(struct MyFile) * myfiles_size);
    if (myfiles == NULL) {
        perror("malloc error");
        exit(1);
    }
    // 把所有内存清零，这样指针默认就是 NULL，st 里的数值也是 0
    memset(myfiles, 0, sizeof(struct MyFile) * myfiles_size);
    size_t count = 0;
    // 获得dir里面的所有文件名称
    while (1) {
        tmp_dir = readdir(cur_dir);
        if (tmp_dir == NULL) break;

        myfiles[count].name = strdup(tmp_dir->d_name);  //保存name
        count++;
        if (count >= myfiles_size) {
            myfiles_size += 16; 
            myfiles = realloc(myfiles, sizeof(struct MyFile) * myfiles_size);
        }
    }
    // 根据文件名->stat
    int ret = 0;
    off_t total = 0;    // 顺便获得 total
    // 下面3个参数--------动态对齐
    int max_links_len = 0;      //顺便获得所有文件中,一个文件最大链接数
    int max_size_len = 0;       //顺便获得，所有文件中，最大的size;
    char temp_len_buf[64] = {0};    //用于接收 数字变成字符      
    for (int i = 0; i < count; i++) {
        ret = lstat(myfiles[i].name, &myfiles[i].st);
        if (ret < 0) {
            perror("lstat()");
            free(myfiles);
            return;
        }
        total += myfiles[i].st.st_blocks;
        // 这4段是用来实现-------------动态对齐
        int l_len = sprintf(temp_len_buf, "%lu", myfiles[i].st.st_nlink);
        if (l_len > max_links_len) max_links_len = l_len;
        int s_len = sprintf(temp_len_buf, "%ld", myfiles[i].st.st_size);
        if (s_len > max_size_len) max_size_len = s_len;
    }
    printf("total %lu", total/2);
    for (int i = 0; i < count; i++) {
        if (strcmp(myfiles[i].name, ".") == 0 || strcmp(myfiles[i].name, "..") == 0) continue;
        char mode_buf[11] = {0};
        char time_buf[64] = {0};
        char file_name_buf[512] = {0};      // 用于输出的文件名
        struct passwd *tp_uid;      // 用于输出 文件所在用户
        struct group *tp_gid;       // 用于输出 文件所在组名
        mode_to_string(myfiles[i].st, mode_buf);        // 处理 权限显示
        stat_time(myfiles[i].st, time_buf, 64);         // 处理 时间
        tp_uid = getpwuid(myfiles[i].st.st_uid);
        if (tp_uid == NULL) {
            perror("getpwuid()");
            free(myfiles);
            return;
        }
        tp_gid = getgrgid(myfiles[i].st.st_gid);
        if (tp_gid == NULL) {
            perror("getpwuid()");
            free(myfiles);
            return;
        } 

        if (mode_buf[0] == 'l') {
            char link_name_buf[256];
            if (Readlink(myfiles[i].name, link_name_buf, sizeof(link_name_buf)) != -1)
                sprintf(file_name_buf, "%s -> %s", myfiles[i].name, link_name_buf);
            else {
                free(myfiles);
                return;
            }
        } else {
            sprintf(file_name_buf, "%s", myfiles[i].name);
        }    
        
        printf("\n%s %*lu %s %s %*ld %s %s",
                mode_buf,
                max_links_len, myfiles[i].st.st_nlink,
                tp_uid->pw_name,
                tp_gid->gr_name,
                max_size_len, myfiles[i].st.st_size,
                time_buf,
                file_name_buf);            
    }
    printf("\n保存成功\n");
}


// qsort的回调函数
int compare(const void *a, const void *b) {
    return strcmp(((struct MyFile *)a)->name, ((struct MyFile *)b)->name);
}

// 按列动态自适应对齐算法
/**
 * @brief 栅格列宽自适应计算
 * @param files  文件结构体数组
 * @param count  总文件数
 * @param cols   打算分几列（比如 5）
 * @param col_widths 存结果的数组
 */
void calc_adaptive_grid(struct MyFile *files, size_t count, int cols, int *col_widths) {
    for (int i = 0, j = 0; i < count; i++) {
        j = i%cols;
        if (col_widths[j] < strlen(files[i].name)) col_widths[j] = strlen(files[i].name);
    }
    return;
}

// 把 st_mode 里的二进制位（Mode）转换成我们人类能看懂的字符串（String）
void mode_to_string(const struct stat st, char *buf) {
    // 判断文件类型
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

    // 返回权限值中0-8位到buf中-rwx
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
    buf[10] = '\0';
    return;
}

// 时间函数
void stat_time(const struct stat st, char *buf, int buf_size) {
    struct tm *t = localtime(&st.st_mtime);
    strftime(buf, buf_size, "%b %e %H:%M", t);
    return;
}
// 重新 写的一个readlink,让最后一位为'\0'
int Readlink(const char *pathname, char *buf, size_t bufsiz) {
    int ret = 0;
    ret = readlink(pathname, buf, bufsiz);      // 返回的是字节数
    if (ret < 0) {
        perror("readlink()");
        return -1;
    }
    buf[ret] = '\0';
    return ret;
}

