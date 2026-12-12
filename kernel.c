#include "kernel.h"
#include "common.h"

extern char __bss[], __bss_end[], __stack_top[];
extern char _binary_user_bin_start[], _binary_user_bin_size[];

uint32_t *kernel_page_table;

struct sbiret sbi_call(long arg0, long arg1, long arg2, long arg3, long arg4,
                       long arg5, long fid, long eid) {
    register long a0 __asm__("a0") = arg0;
    register long a1 __asm__("a1") = arg1;
    register long a2 __asm__("a2") = arg2;
    register long a3 __asm__("a3") = arg3;
    register long a4 __asm__("a4") = arg4;
    register long a5 __asm__("a5") = arg5;
    register long a6 __asm__("a6") = fid;
    register long a7 __asm__("a7") = eid;

    __asm__ __volatile__("ecall"
                         : "=r"(a0), "=r"(a1)
                         : "r"(a0), "r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a5),
                           "r"(a6), "r"(a7)
                         : "memory");
    return (struct sbiret){.error = a0, .value = a1};
}

void putchar(char ch) {
    sbi_call(ch, 0, 0, 0, 0, 0, 0, 1 /* Console Putchar */);
}

void kernel_main(void) {
    memset(__bss, 0, (size_t) __bss_end - (size_t) __bss);

    printf("\n\nHello World!\n");
    printf("1 + 2 = %d, %x\n", 1 + 2, 0x1234abcd);

    WRITE_CSR(stvec, (uint32_t) kernel_entry);

    idle_proc = create_process(NULL, 0);
    idle_proc->pid = 0;
    idle_proc->state = PROC_EXITED;
    current_proc = idle_proc;

    struct process *user_proc = create_process(_binary_user_bin_start, (size_t) _binary_user_bin_size);
    proc_table[1] = user_proc;
    uint32_t user_sp = user_proc->sp;

    printf("starting user process\n");

    virtio_blk_init();
    fs_init();

    // ユーザープログラムを直接呼び出し（スタックポインタをユーザースタックに設定）
    __asm__ __volatile__("mv sp, %0" :: "r"(user_sp));
    void (*user_main)(void) = (void (*)(void))USER_BASE;
    user_main();
    PANIC("returned from user mode");
}

__attribute__((naked)) void user_entry(void) {
    __asm__ __volatile__(
        "csrw sepc, %[sepc]\n"
        "csrw sstatus, %[sstatus]\n"
        "sret\n"
        :
        : [sepc] "r" (USER_BASE),
          [sstatus] "r" (SSTATUS_SPIE | SSTATUS_SUM)
    );
}

__attribute__((naked))
__attribute__((aligned(4)))
void kernel_entry(void) {
    __asm__ __volatile__(
        "csrw sscratch, sp\n"
        "addi sp, sp, -4 * 32\n"
        "sw s0,  4 * 31(sp)\n"
        "csrrw s0, satp, zero\n"
        "sw ra,  4 * 0(sp)\n"
        "sw gp,  4 * 1(sp)\n"
        "sw tp,  4 * 2(sp)\n"
        "sw t0,  4 * 3(sp)\n"
        "sw t1,  4 * 4(sp)\n"
        "sw t2,  4 * 5(sp)\n"
        "sw t3,  4 * 6(sp)\n"
        "sw t4,  4 * 7(sp)\n"
        "sw t5,  4 * 8(sp)\n"
        "sw t6,  4 * 9(sp)\n"
        "sw a0,  4 * 10(sp)\n"
        "sw a1,  4 * 11(sp)\n"
        "sw a2,  4 * 12(sp)\n"
        "sw a3,  4 * 13(sp)\n"
        "sw a4,  4 * 14(sp)\n"
        "sw a5,  4 * 15(sp)\n"
        "sw a6,  4 * 16(sp)\n"
        "sw a7,  4 * 17(sp)\n"
        "sw s0,  4 * 18(sp)\n"
        "sw s1,  4 * 19(sp)\n"
        "sw s2,  4 * 20(sp)\n"
        "sw s3,  4 * 21(sp)\n"
        "sw s4,  4 * 22(sp)\n"
        "sw s5,  4 * 23(sp)\n"
        "sw s6,  4 * 24(sp)\n"
        "sw s7,  4 * 25(sp)\n"
        "sw s8,  4 * 26(sp)\n"
        "sw s9,  4 * 27(sp)\n"
        "sw s10, 4 * 28(sp)\n"
        "sw s11, 4 * 29(sp)\n"

        "csrr a0, sscratch\n"
        "sw a0, 4 * 30(sp)\n"

        "mv a0, sp\n"
        "call handle_trap\n"

        "lw ra,  4 * 0(sp)\n"
        "lw gp,  4 * 1(sp)\n"
        "lw tp,  4 * 2(sp)\n"
        "lw t0,  4 * 3(sp)\n"
        "lw t1,  4 * 4(sp)\n"
        "lw t2,  4 * 5(sp)\n"
        "lw t3,  4 * 6(sp)\n"
        "lw t4,  4 * 7(sp)\n"
        "lw t5,  4 * 8(sp)\n"
        "lw a0,  4 * 10(sp)\n"
        "lw a1,  4 * 11(sp)\n"
        "lw a2,  4 * 12(sp)\n"
        "lw a3,  4 * 13(sp)\n"
        "lw a4,  4 * 14(sp)\n"
        "lw a5,  4 * 15(sp)\n"
        "lw a6,  4 * 16(sp)\n"
        "lw a7,  4 * 17(sp)\n"
        "lw s0,  4 * 18(sp)\n"
        "csrw satp, s0\n"
        "lw s1,  4 * 19(sp)\n"
        "lw s2,  4 * 20(sp)\n"
        "lw s3,  4 * 21(sp)\n"
        "lw s4,  4 * 22(sp)\n"
        "lw s5,  4 * 23(sp)\n"
        "lw s6,  4 * 24(sp)\n"
        "lw s7,  4 * 25(sp)\n"
        "lw s8,  4 * 26(sp)\n"
        "lw s9,  4 * 27(sp)\n"
        "lw s10, 4 * 28(sp)\n"
        "lw s11, 4 * 29(sp)\n"
        "lw s0,  4 * 31(sp)\n"
        "lw sp,  4 * 30(sp)\n"
        "sret\n"
    );
}

void handle_trap(struct trap_frame *f) {
    uint32_t scause = READ_CSR(scause);
    uint32_t stval = READ_CSR(stval);
    uint32_t user_pc = READ_CSR(sepc);
    if (scause == SCAUSE_ECALL || scause == 9) {
        handle_syscall(f);
        user_pc += 4;
        WRITE_CSR(sepc, user_pc);
    } else {
        PANIC("unexpected trap scause=%x, stval=%x, sepc=%x\n", scause, stval, user_pc);
    }
}

int getchar(void) {
    struct sbiret ret = sbi_call(0, 0, 0, 0, 0, 0, 0, 2);
    return (int) ret.error;
}

void handle_syscall(struct trap_frame *f) {
    switch (f->a3) {
        case SYS_PUTCHAR:
            {
                volatile char *uart = (volatile char *)0x10000000;
                while (!(*(volatile char *)(uart + 5) & 0x20))
                    ;
                *uart = (char)f->a0;
            }
            break;
        case SYS_GETCHAR:
            {
                volatile char *uart = (volatile char *)0x10000000;
                while (!(*(volatile char *)(uart + 5) & 0x01))
                    ;
                f->a0 = (int)*(volatile char *)uart;
            }
            break;
        case SYS_EXIT:
            {
                volatile char *uart = (volatile char *)0x10000000;
                const char *msg = "process exited\n";
                while (*msg) {
                    while (!(*(volatile char *)(uart + 5) & 0x20))
                        ;
                    *uart = *msg++;
                }
            }
            current_proc->state = PROC_EXITED;
            yield();
            PANIC("unreachable");
        case SYS_READFILE:
        case SYS_WRITEFILE: {
            const char *filename = (const char *) f->a0;
            char *buf = (char *) f->a1;
            int len = f->a2;
            struct file *file = fs_lookup(filename);
            if (!file) {
                printf("file not found: %s\n", filename);
                f->a0 = -1;
                break;
            }

            if (len > (int) sizeof(file->data))
                len = file->size;

            if (f->a3 == SYS_WRITEFILE) {
                memcpy(file->data, buf, len);
                file->size = len;
                fs_flush();
            } else {
                memcpy(buf, file->data, len);
            }

            f->a0 = len;
            break;
        }
        default:
            PANIC("unexpected syscall a3=%x\n", f->a3);
    }
}

static uint32_t free_ram_ptr;

uint32_t alloc_pages(uint32_t n) {
    if (free_ram_ptr == 0)
        free_ram_ptr = (uint32_t) __free_ram_end;
    uint32_t p = free_ram_ptr;
    free_ram_ptr += n * PAGE_SIZE;
    return p;
}

void map_page(uint32_t *table1, uint32_t vaddr, uint32_t paddr, uint32_t flags) {
    if (!is_aligned(vaddr, PAGE_SIZE))
        PANIC("unaligned vaddr %x", vaddr);

    if (!is_aligned(paddr, PAGE_SIZE))
        PANIC("unaligned paddr %x", paddr);

    uint32_t vpn1 = (vaddr >> 22) & 0x3ff;
    if ((table1[vpn1] & PAGE_V) == 0) {
        uint32_t pt_paddr = alloc_pages(1);
        table1[vpn1] = ((pt_paddr / PAGE_SIZE) << 10) | PAGE_V;
    }

    uint32_t vpn0 = (vaddr >> 12) & 0x3ff;
    uint32_t *table0 = (uint32_t *) ((table1[vpn1] >> 10) * PAGE_SIZE);
    table0[vpn0] = ((paddr / PAGE_SIZE) << 10) | flags | PAGE_V;
}

__attribute__((naked))
void switch_context(uint32_t *from, uint32_t *to) {
    __asm__ __volatile__(
        "sw ra,  0(a0)\n"
        "sw sp,  4(a0)\n"
        "sw s0,  8(a0)\n"
        "sw s1,  12(a0)\n"
        "sw s2,  16(a0)\n"
        "sw s3,  20(a0)\n"
        "sw s4,  24(a0)\n"
        "sw s5,  28(a0)\n"
        "sw s6,  32(a0)\n"
        "sw s7,  36(a0)\n"
        "sw s8,  40(a0)\n"
        "sw s9,  44(a0)\n"
        "sw s10, 48(a0)\n"
        "sw s11, 52(a0)\n"

        // ページテーブルを切り替える (satp)
        // 一時的に無効化: すべてのプロセスでカーネルページテーブルを共有
        // "lw t0, 56(a1)\n"       // t0 = next->page_table (physical address)
        // "srli t0, t0, 12\n"     // t0 = page table PPN
        // "lui t1, 0x80000\n"     // t1 = SATP_SV32 (1 << 31)
        // "or t0, t0, t1\n"       // t0 = satp value
        // "csrw satp, t0\n"
        // "sfence.vma\n"
        "lw ra,  0(a1)\n"
        "lw sp,  4(a1)\n"
        "lw s0,  8(a1)\n"
        "lw s1,  12(a1)\n"
        "lw s2,  16(a1)\n"
        "lw s3,  20(a1)\n"
        "lw s4,  24(a1)\n"
        "lw s5,  28(a1)\n"
        "lw s6,  32(a1)\n"
        "lw s7,  36(a1)\n"
        "lw s8,  40(a1)\n"
        "lw s9,  44(a1)\n"
        "lw s10, 48(a1)\n"
        "lw s11, 52(a1)\n"
        "ret\n"
        :
        :
    );
}

struct process *create_process(const void *image, size_t image_size) {
    struct process *proc = (struct process *) alloc_pages(1);
    if (!proc)
        return NULL;
    proc->pid = proc_count++;
    proc->state = PROC_RUNNABLE;
    proc->page_table = NULL;

    // ユーザーイメージをコピー（ページング無効化のためUSER_BASEで実行）
    uint32_t user_pages = (image_size + PAGE_SIZE - 1) / PAGE_SIZE + 4;
    for (uint32_t off = 0; off < user_pages * PAGE_SIZE; off += PAGE_SIZE) {
        uint32_t page = USER_BASE + off;
        memset((void *) page, 0, PAGE_SIZE);
        if (off < image_size) {
            uint32_t copy_size = PAGE_SIZE <= image_size - off ? PAGE_SIZE : image_size - off;
            memcpy((void *) page, image + off, copy_size);
        }
    }

    // ユーザースタックを別途確保
    proc->stack = (uint8_t *) alloc_pages(2);

    proc->ra = USER_BASE;
    proc->sp = (uint32_t) proc->stack + 2 * PAGE_SIZE;
    if (proc->pid < PROC_MAX)
        proc_table[proc->pid] = proc;
    return proc;
}

void yield(void) {
    struct process *next = NULL;
    for (int i = 0; i < PROC_MAX; i++) {
        struct process *p = proc_table[i];
        if (p != NULL && p->state == PROC_RUNNABLE && p != current_proc) {
            next = p;
            break;
        }
    }

    if (next == NULL)
        return;

    struct process *prev = current_proc;
    current_proc = next;
    switch_context(&prev->ra, &next->ra);
}

__attribute__((section(".text.boot")))
__attribute__((naked))
void boot(void) {
    __asm__ __volatile__(
        "mv sp, %[stack_top]\n"
        "j kernel_main\n"
        :
        : [stack_top] "r" (__stack_top)
    );
}

static struct virtio_virtq *blk_request_vq;
static struct virtio_blk_req *blk_req;
static paddr_t blk_req_paddr;
static uint64_t blk_capacity;

uint32_t virtio_reg_read32(unsigned offset) {
    return *((volatile uint32_t *) (VIRTIO_BLK_PADDR + offset));
}

uint64_t virtio_reg_read64(unsigned offset) {
    return *((volatile uint64_t *) (VIRTIO_BLK_PADDR + offset));
}

void virtio_reg_write32(unsigned offset, uint32_t value) {
    *((volatile uint32_t *) (VIRTIO_BLK_PADDR + offset)) = value;
}

void virtio_reg_fetch_and_or32(unsigned offset, uint32_t value) {
    virtio_reg_write32(offset, virtio_reg_read32(offset) | value);
}

struct virtio_virtq *virtq_init(unsigned index) {
    paddr_t virtq_paddr = alloc_pages(align_up(sizeof(struct virtio_virtq), PAGE_SIZE) / PAGE_SIZE);
    struct virtio_virtq *vq = (struct virtio_virtq *) virtq_paddr;
    vq->queue_index = index;
    vq->used_index = (volatile uint16_t *) &vq->used.index;
    vq->avail.flags = VIRTQ_AVAIL_F_NO_INTERRUPT;
    vq->avail.index = 0;
    vq->used.flags = 0;
    vq->used.index = 0;
    vq->last_used_index = 0;
    virtio_reg_write32(VIRTIO_REG_QUEUE_SEL, index);
    virtio_reg_write32(VIRTIO_REG_QUEUE_NUM, VIRTQ_ENTRY_NUM);
    virtio_reg_write32(VIRTIO_REG_QUEUE_PFN, virtq_paddr / PAGE_SIZE);
    virtio_reg_write32(VIRTIO_REG_QUEUE_READY, 1);
    return vq;
}

void virtio_blk_init(void) {
    if (virtio_reg_read32(VIRTIO_REG_MAGIC) != 0x74726976)
        PANIC("virtio: invalid magic value");
    if (virtio_reg_read32(VIRTIO_REG_VERSION) != 1)
        PANIC("virtio: invalid version");
    if (virtio_reg_read32(VIRTIO_REG_DEVICE_ID) != VIRTIO_DEVICE_BLK)
        PANIC("virtio: invalid device id");

    virtio_reg_write32(VIRTIO_REG_DEVICE_STATUS, 0);
    virtio_reg_fetch_and_or32(VIRTIO_REG_DEVICE_STATUS, VIRTIO_STATUS_ACK);
    virtio_reg_fetch_and_or32(VIRTIO_REG_DEVICE_STATUS, VIRTIO_STATUS_DRIVER);
    virtio_reg_write32(VIRTIO_REG_PAGE_SIZE, PAGE_SIZE);

    blk_request_vq = virtq_init(0);

    virtio_reg_write32(VIRTIO_REG_DEVICE_STATUS, VIRTIO_STATUS_DRIVER_OK);

    blk_capacity = virtio_reg_read64(VIRTIO_REG_DEVICE_CONFIG + 0) * SECTOR_SIZE;
    printf("virtio-blk: capacity is %d bytes\n", (int) blk_capacity);

    blk_req_paddr = alloc_pages(align_up(sizeof(*blk_req), PAGE_SIZE) / PAGE_SIZE);
    blk_req = (struct virtio_blk_req *) blk_req_paddr;
}

void virtq_kick(struct virtio_virtq *vq, int desc_index) {
    vq->avail.ring[vq->avail.index % VIRTQ_ENTRY_NUM] = desc_index;
    vq->avail.index++;
    __sync_synchronize();
    virtio_reg_write32(VIRTIO_REG_QUEUE_NOTIFY, vq->queue_index);
    vq->last_used_index++;
}

bool virtq_is_busy(struct virtio_virtq *vq) {
    return vq->last_used_index != *vq->used_index;
}

void read_write_disk(void *buf, unsigned sector, int is_write) {
    if (sector >= blk_capacity / SECTOR_SIZE) {
        printf("virtio: tried to read/write sector=%d, but capacity is %d\n",
               sector, blk_capacity / SECTOR_SIZE);
        return;
    }

    blk_req->sector = sector;
    blk_req->reserved = 0;
    blk_req->type = is_write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN;
    if (is_write)
        memcpy(blk_req->data, buf, SECTOR_SIZE);

    struct virtio_virtq *vq = blk_request_vq;
    vq->descs[0].addr = blk_req_paddr;
    vq->descs[0].len = sizeof(uint32_t) * 2 + sizeof(uint64_t);
    vq->descs[0].flags = VIRTQ_DESC_F_NEXT;
    vq->descs[0].next = 1;

    vq->descs[1].addr = blk_req_paddr + offsetof(struct virtio_blk_req, data);
    vq->descs[1].len = SECTOR_SIZE;
    vq->descs[1].flags = VIRTQ_DESC_F_NEXT | (is_write ? 0 : VIRTQ_DESC_F_WRITE);
    vq->descs[1].next = 2;

    vq->descs[2].addr = blk_req_paddr + offsetof(struct virtio_blk_req, status);
    vq->descs[2].len = sizeof(uint8_t);
    vq->descs[2].flags = VIRTQ_DESC_F_WRITE;

    virtq_kick(vq, 0);

    volatile int timeout = 1000000;
    while (virtq_is_busy(vq) && timeout-- > 0)
        ;

    vq->last_used_index = *vq->used_index;

    if (blk_req->status != 0) {
        printf("virtio: warn: failed to read/write sector=%d status=%d\n",
               sector, blk_req->status);
        return;
    }

    if (!is_write)
        memcpy(buf, blk_req->data, SECTOR_SIZE);
}

struct file files[FILES_MAX];
uint8_t disk[DISK_MAX_SIZE];

int oct2int(char *oct, int len) {
    int dec = 0;
    for (int i = 0; i < len; i++) {
        if (oct[i] < '0' || oct[i] > '7')
            break;
        dec = dec * 8 + (oct[i] - '0');
    }
    return dec;
}

void fs_init(void) {
    for (unsigned sector = 0; sector < sizeof(disk) / SECTOR_SIZE; sector++)
        read_write_disk(&disk[sector * SECTOR_SIZE], sector, false);

    unsigned off = 0;
    for (int i = 0; i < FILES_MAX; i++) {
        struct tar_header *header = (struct tar_header *) &disk[off];
        if (header->name[0] == '\0')
            break;
        off += align_up(sizeof(struct tar_header) + 512, SECTOR_SIZE);
    }
}

struct file *fs_lookup(const char *filename) {
    for (int i = 0; i < FILES_MAX; i++) {
        struct file *file = &files[i];
        if (!strcmp(file->name, filename))
            return file;
    }
    return NULL;
}

void fs_flush(void) {
    memset(disk, 0, sizeof(disk));
    unsigned off = 0;
    for (int file_i = 0; file_i < FILES_MAX; file_i++) {
        struct file *file = &files[file_i];
        if (!file->in_use)
            continue;

        struct tar_header *header = (struct tar_header *) &disk[off];
        memset(header, 0, sizeof(*header));
        strcpy(header->name, file->name);
        strcpy(header->mode, "000644");
        strcpy(header->magic, "ustar");
        strcpy(header->version, "00");
        header->type = '0';

        int filesz = file->size;
        for (int i = sizeof(header->size); i > 0; i--) {
            header->size[i - 1] = (filesz % 8) + '0';
            filesz /= 8;
        }

        int checksum = ' ' * sizeof(header->checksum);
        for (unsigned i = 0; i < sizeof(struct tar_header); i++)
            checksum += (unsigned char) disk[off + i];

        for (int i = 5; i >= 0; i--) {
            header->checksum[i] = (checksum % 8) + '0';
            checksum /= 8;
        }

        memcpy(header->data, file->data, file->size);
        off += align_up(sizeof(struct tar_header) + file->size, SECTOR_SIZE);
    }

    for (unsigned sector = 0; sector < sizeof(disk) / SECTOR_SIZE; sector++)
        read_write_disk(&disk[sector * SECTOR_SIZE], sector, true);

    printf("wrote %d bytes to disk\n", sizeof(disk));
}

#if 0
#define ENV_MAX     16
#define ENV_NAME_LEN 32
#define ENV_VAL_LEN  128

struct env_var {
    bool in_use;
    char name[ENV_NAME_LEN];
    char value[ENV_VAL_LEN];
};

static struct env_var env_table[ENV_MAX];

const char *env_get(const char *name) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (env_table[i].in_use && !strcmp(env_table[i].name, name))
            return env_table[i].value;
    }
    return NULL;
}

int env_set(const char *name, const char *value) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (!env_table[i].in_use) {
            env_table[i].in_use = true;
            strcpy(env_table[i].name, name);
            strcpy(env_table[i].value, value);
            return 0;
        }
        if (env_table[i].in_use && !strcmp(env_table[i].name, name)) {
            strcpy(env_table[i].value, value);
            return 0;
        }
    }
    return -1;
}

int env_unset(const char *name) {
    for (int i = 0; i < ENV_MAX; i++) {
        if (env_table[i].in_use && !strcmp(env_table[i].name, name)) {
            env_table[i].in_use = false;
            return 0;
        }
    }
    return -1;
}

#define PKG_MAX       8
#define PKG_NAME_LEN  32
#define PKG_DESC_LEN  64

struct package {
    bool installed;
    char name[PKG_NAME_LEN];
    char desc[PKG_DESC_LEN];
};

static struct package pkg_db[PKG_MAX];
static int pkg_count = 0;

static const char *builtin_pkgs[][2] = {
    {"vim", "Text editor"},
    {"gcc", "C compiler"},
    {"make", "Build automation tool"},
    {"git", "Version control system"},
    {"curl", "URL transfer tool"},
    {"python", "Programming language"},
    {"zsh", "Z shell"},
    {"apt", "Package manager"},
};

void pkg_init(void) {
    pkg_count = 0;
    for (int i = 0; i < (int)(sizeof(builtin_pkgs) / sizeof(builtin_pkgs[0])); i++) {
        if (pkg_count >= PKG_MAX)
            break;
        struct package *p = &pkg_db[pkg_count++];
        p->installed = false;
        strcpy(p->name, builtin_pkgs[i][0]);
        strcpy(p->desc, builtin_pkgs[i][1]);
    }
}

struct package *pkg_lookup(const char *name) {
    for (int i = 0; i < pkg_count; i++) {
        if (!strcmp(pkg_db[i].name, name))
            return &pkg_db[i];
    }
    return NULL;
}

int pkg_install(const char *name) {
    struct package *p = pkg_lookup(name);
    if (!p)
        return -1;
    p->installed = true;
    return 0;
}

int pkg_remove(const char *name) {
    struct package *p = pkg_lookup(name);
    if (!p)
        return -1;
    p->installed = false;
    return 0;
}

void handle_apt(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: apt <install|remove|list|search> <package>\n");
        return;
    }

    if (strcmp(argv[1], "list") == 0) {
        printf("Installed packages:\n");
        for (int i = 0; i < pkg_count; i++) {
            if (pkg_db[i].installed)
                printf("  %s - %s\n", pkg_db[i].name, pkg_db[i].desc);
        }
        return;
    }

    if (strcmp(argv[1], "search") == 0) {
        if (argc < 3) {
            printf("Usage: apt search <package>\n");
            return;
        }
        struct package *p = pkg_lookup(argv[2]);
        if (p)
            printf("%s - %s%s\n", p->name, p->desc, p->installed ? " [installed]" : "");
        else
            printf("Package not found: %s\n", argv[2]);
        return;
    }

    if (strcmp(argv[1], "install") == 0) {
        if (argc < 3) {
            printf("Usage: apt install <package>\n");
            return;
        }
        if (pkg_install(argv[2]) == 0)
            printf("Installed %s\n", argv[2]);
        else
            printf("Package not found: %s\n", argv[2]);
        return;
    }

    if (strcmp(argv[1], "remove") == 0) {
        if (argc < 3) {
            printf("Usage: apt remove <package>\n");
            return;
        }
        if (pkg_remove(argv[2]) == 0)
            printf("Removed %s\n", argv[2]);
        else
            printf("Package not found: %s\n", argv[2]);
        return;
    }

    printf("Unknown apt subcommand: %s\n", argv[1]);
}

#define CMD_MAX     8
#define CMD_NAME_LEN 16
#define CMD_MAX_ARGS 8

struct builtin_cmd {
    char name[CMD_NAME_LEN];
    void (*func)(int argc, char **argv);
    char desc[64];
};

static struct builtin_cmd cmd_table[CMD_MAX];
static int cmd_count = 0;

void cmd_register(const char *name, void (*func)(int, char **), const char *desc) {
    if (cmd_count >= CMD_MAX)
        return;
    struct builtin_cmd *c = &cmd_table[cmd_count++];
    strcpy(c->name, name);
    c->func = func;
    strcpy(c->desc, desc);
}

struct builtin_cmd *cmd_lookup(const char *name) {
    for (int i = 0; i < cmd_count; i++) {
        if (!strcmp(cmd_table[i].name, name))
            return &cmd_table[i];
    }
    return NULL;
}

void cmd_help(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("Builtin commands:\n");
    for (int i = 0; i < cmd_count; i++)
        printf("  %-10s %s\n", cmd_table[i].name, cmd_table[i].desc);
}

void cmd_exit(int argc, char **argv) {
    (void) argc; (void) argv;
    exit();
}

void cmd_echo(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            putchar(' ');
        printf("%s", argv[i]);
    }
    putchar('\n');
}

void cmd_pwd(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("/\n");
}

void cmd_cd(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("cd: no directories supported\n");
}

void cmd_ls(int argc, char **argv) {
    (void) argc; (void) argv;
    printf("Files:\n");
    for (int i = 0; i < FILES_MAX; i++) {
        if (files[i].in_use)
            printf("  %s (%d bytes)\n", files[i].name, (int) files[i].size);
    }
}

void cmd_cat(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: cat <file>\n");
        return;
    }
    struct file *f = fs_lookup(argv[1]);
    if (!f) {
        printf("cat: no such file: %s\n", argv[1]);
        return;
    }
    for (size_t i = 0; i < f->size; i++)
        putchar(f->data[i]);
    putchar('\n');
}

void cmd_set(int argc, char **argv) {
    if (argc < 3) {
        printf("Usage: set <name> <value>\n");
        return;
    }
    if (env_set(argv[1], argv[2]) != 0)
        printf("set: environment full\n");
}

void cmd_env(int argc, char **argv) {
    (void) argc; (void) argv;
    for (int i = 0; i < ENV_MAX; i++) {
        if (env_table[i].in_use)
            printf("%s=%s\n", env_table[i].name, env_table[i].value);
    }
}

void cmd_unset(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: unset <name>\n");
        return;
    }
    env_unset(argv[1]);
}

void cmd_apt(int argc, char **argv) {
    handle_apt(argc, argv);
}
#endif

