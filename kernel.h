#pragma once

#include "common.h"

#define PANIC(fmt, ...)                                                      \
    do {                                                                     \
        printf("PANIC: %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
        for (;;);                                                            \
    } while (0)

#define SATP_SV32 (1u << 31)
#define PAGE_SIZE 4096
#define PAGE_V    (1 << 0)   // 有効化ビット
#define PAGE_R    (1 << 1)   // 読み込み可能
#define PAGE_W    (1 << 2)   // 書き込み可能
#define PAGE_X    (1 << 3)   // 実行可能
#define PAGE_U    (1 << 4)   // ユーザーモードでアクセス可能

#define SCAUSE_ECALL 8

#define SSTATUS_SPIE (1 << 5)
#define SSTATUS_SUM  (1 << 18)
#define SSTATUS_SPP  (1 << 8)

#define is_aligned(x, align) (((x) & ((align) - 1)) == 0)
#define align_up(x, align) (((x) + (align) - 1) & ~((align) - 1))
#define offsetof(type, member) __builtin_offsetof(type, member)

typedef uint32_t paddr_t;
typedef uint32_t vaddr_t;

#define USER_BASE 0x80240000

#define VIRTIO_BLK_PADDR  0x10001000

#define VIRTIO_REG_MAGIC         0x00
#define VIRTIO_REG_VERSION       0x04
#define VIRTIO_REG_DEVICE_ID     0x08
#define VIRTIO_REG_PAGE_SIZE     0x28
#define VIRTIO_REG_QUEUE_SEL     0x30
#define VIRTIO_REG_QUEUE_NUM_MAX 0x34
#define VIRTIO_REG_QUEUE_NUM     0x38
#define VIRTIO_REG_QUEUE_PFN     0x40
#define VIRTIO_REG_QUEUE_READY   0x44
#define VIRTIO_REG_QUEUE_NOTIFY  0x50
#define VIRTIO_REG_DEVICE_STATUS 0x70
#define VIRTIO_REG_DEVICE_CONFIG 0x100
#define VIRTIO_STATUS_ACK       1
#define VIRTIO_STATUS_DRIVER    2
#define VIRTIO_STATUS_DRIVER_OK 4
#define VIRTQ_DESC_F_NEXT          1
#define VIRTQ_DESC_F_WRITE         2
#define VIRTQ_AVAIL_F_NO_INTERRUPT 1
#define VIRTIO_BLK_T_IN  0
#define VIRTIO_BLK_T_OUT 1

#define SECTOR_SIZE       512
#define VIRTQ_ENTRY_NUM   16
#define VIRTIO_DEVICE_BLK 2

#define FILES_MAX      2
#define DISK_MAX_SIZE  2048

struct sbiret {
    long error;
    long value;
};

struct trap_frame {
    uint32_t ra;
    uint32_t gp;
    uint32_t tp;
    uint32_t t0;
    uint32_t t1;
    uint32_t t2;
    uint32_t t3;
    uint32_t t4;
    uint32_t t5;
    uint32_t t6;
    uint32_t a0;
    uint32_t a1;
    uint32_t a2;
    uint32_t a3;
    uint32_t a4;
    uint32_t a5;
    uint32_t a6;
    uint32_t a7;
    uint32_t s0;
    uint32_t s1;
    uint32_t s2;
    uint32_t s3;
    uint32_t s4;
    uint32_t s5;
    uint32_t s6;
    uint32_t s7;
    uint32_t s8;
    uint32_t s9;
    uint32_t s10;
    uint32_t s11;
    uint32_t sp;
} __attribute__((packed));

#define READ_CSR(reg)                                                          \
    ({                                                                         \
        unsigned long __tmp;                                                   \
        __asm__ __volatile__("csrr %0, " #reg : "=r"(__tmp));                  \
        __tmp;                                                                 \
    })

#define WRITE_CSR(reg, value)                                                  \
    do {                                                                       \
        uint32_t __tmp = (value);                                              \
        __asm__ __volatile__("csrw " #reg ", %0" ::"r"(__tmp));                \
    } while (0)

struct virtq_desc {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} __attribute__((packed));

struct virtq_avail {
    uint16_t flags;
    uint16_t index;
    uint16_t ring[VIRTQ_ENTRY_NUM];
} __attribute__((packed));

struct virtq_used_elem {
    uint32_t id;
    uint32_t len;
} __attribute__((packed));

struct virtq_used {
    uint16_t flags;
    uint16_t index;
    struct virtq_used_elem ring[VIRTQ_ENTRY_NUM];
} __attribute__((packed));

struct virtio_virtq {
    struct virtq_desc descs[VIRTQ_ENTRY_NUM];
    struct virtq_avail avail;
    struct virtq_used used __attribute__((aligned(PAGE_SIZE)));
    int queue_index;
    volatile uint16_t *used_index;
    uint16_t last_used_index;
} __attribute__((packed));

struct virtio_blk_req {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
    uint8_t data[512];
    uint8_t status;
} __attribute__((packed));

struct tar_header {
    char name[100];
    char mode[8];
    char uid[8];
    char gid[8];
    char size[12];
    char mtime[12];
    char checksum[8];
    char type;
    char linkname[100];
    char magic[6];
    char version[2];
    char uname[32];
    char gname[32];
    char devmajor[8];
    char devminor[8];
    char prefix[155];
    char padding[12];
    char data[];
} __attribute__((packed));

struct file {
    bool in_use;
    char name[100];
    char data[1024];
    size_t size;
};

struct process {
    int pid;
    int state;
    uint32_t ra;
    uint32_t sp;
    uint32_t s0;
    uint32_t s1;
    uint32_t s2;
    uint32_t s3;
    uint32_t s4;
    uint32_t s5;
    uint32_t s6;
    uint32_t s7;
    uint32_t s8;
    uint32_t s9;
    uint32_t s10;
    uint32_t s11;
    uint32_t *page_table;
    uint8_t *stack;
};

#define PROC_RUNNABLE 1
#define PROC_EXITED   2

extern char __kernel_base[];
extern char __free_ram_end[];

void printf(const char *fmt, ...);
void putchar(char ch);
int getchar(void);
void kernel_entry(void);
void map_page(uint32_t *table1, uint32_t vaddr, uint32_t paddr, uint32_t flags);
uint32_t alloc_pages(uint32_t n);
void virtio_blk_init(void);
void fs_init(void);
struct file *fs_lookup(const char *filename);
void handle_syscall(struct trap_frame *f);

#define PROC_MAX 8

struct process *current_proc;
struct process *idle_proc;
struct process *proc_table[PROC_MAX];
int proc_count;

struct process *create_process(const void *image, size_t image_size);
void switch_context(uint32_t *from, uint32_t *to);
void yield(void);

void virtio_blk_init(void);
void read_write_disk(void *buf, unsigned sector, int is_write);

void fs_init(void);
struct file *fs_lookup(const char *filename);
void fs_flush(void);

#if 0
#define ENV_MAX     16
#define ENV_NAME_LEN 32
#define ENV_VAL_LEN  128

struct env_var {
    bool in_use;
    char name[ENV_NAME_LEN];
    char value[ENV_VAL_LEN];
};

const char *env_get(const char *name);
int env_set(const char *name, const char *value);
int env_unset(const char *name);

#define PKG_MAX       8
#define PKG_NAME_LEN  32
#define PKG_DESC_LEN  64

struct package {
    bool installed;
    char name[PKG_NAME_LEN];
    char desc[PKG_DESC_LEN];
};

void pkg_init(void);
struct package *pkg_lookup(const char *name);
int pkg_install(const char *name);
int pkg_remove(const char *name);

#define CMD_MAX     8
#define CMD_NAME_LEN 16
#define CMD_MAX_ARGS 8

struct builtin_cmd {
    char name[CMD_NAME_LEN];
    void (*func)(int argc, char **argv);
    char desc[64];
};

void cmd_register(const char *name, void (*func)(int, char **), const char *desc);
struct builtin_cmd *cmd_lookup(const char *name);

void cmd_help(int argc, char **argv);
void cmd_exit(int argc, char **argv);
void cmd_echo(int argc, char **argv);
void cmd_pwd(int argc, char **argv);
void cmd_cd(int argc, char **argv);
void cmd_ls(int argc, char **argv);
void cmd_cat(int argc, char **argv);
void cmd_set(int argc, char **argv);
void cmd_env(int argc, char **argv);
void cmd_unset(int argc, char **argv);
void cmd_apt(int argc, char **argv);
#endif

