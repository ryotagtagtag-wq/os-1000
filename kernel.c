#include "kernel.h"
#include "common.h"

extern char __bss[], __bss_end[], __stack_top[];
extern char _binary_user_bin_start[], _binary_user_bin_size[];

static void proc_a_entry(void);
static void proc_b_entry(void);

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

    uint32_t *page_table = (uint32_t *) alloc_pages(1);
    for (uint32_t paddr = (uint32_t) __kernel_base;
         paddr < (uint32_t) __stack_top; paddr += PAGE_SIZE)
        map_page(page_table, paddr, paddr, PAGE_R | PAGE_W | PAGE_X);

    __asm__ __volatile__(
        "sfence.vma\n"
        "csrw satp, %[satp]\n"
        "sfence.vma\n"
        :
        : [satp] "r" (SATP_SV32 | ((uint32_t) page_table / PAGE_SIZE))
    );

    idle_proc = create_process(NULL, 0);
    idle_proc->pid = 0;
    idle_proc->state = PROC_EXITED;
    current_proc = idle_proc;

    create_process(_binary_user_bin_start, (size_t) _binary_user_bin_size);

    printf("starting user process\n");
    yield();
    PANIC("switched to idle process");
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
        "addi sp, sp, -4 * 31\n"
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
        "lw t6,  4 * 9(sp)\n"
        "lw a0,  4 * 10(sp)\n"
        "lw a1,  4 * 11(sp)\n"
        "lw a2,  4 * 12(sp)\n"
        "lw a3,  4 * 13(sp)\n"
        "lw a4,  4 * 14(sp)\n"
        "lw a5,  4 * 15(sp)\n"
        "lw a6,  4 * 16(sp)\n"
        "lw a7,  4 * 17(sp)\n"
        "lw s0,  4 * 18(sp)\n"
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
        "lw sp,  4 * 30(sp)\n"
        "sret\n"
    );
}

void handle_trap(struct trap_frame *f) {
    uint32_t scause = READ_CSR(scause);
    uint32_t stval = READ_CSR(stval);
    uint32_t user_pc = READ_CSR(sepc);
    if (scause == SCAUSE_ECALL) {
        handle_syscall(f);
        user_pc += 4;
        WRITE_CSR(sepc, user_pc);
    } else {
        PANIC("unexpected trap scause=%x, stval=%x, sepc=%x\n", scause, stval, user_pc);
    }
}

long getchar(void) {
    struct sbiret ret = sbi_call(0, 0, 0, 0, 0, 0, 0, 2);
    return ret.error;
}

void handle_syscall(struct trap_frame *f) {
    switch (f->a3) {
        case SYS_PUTCHAR:
            putchar(f->a0);
            break;
        case SYS_GETCHAR:
            while (1) {
                long ch = getchar();
                if (ch >= 0) {
                    f->a0 = ch;
                    break;
                }
                yield();
            }
            break;
        case SYS_EXIT:
            printf("process %d exited\n", current_proc->pid);
            current_proc->state = PROC_EXITED;
            yield();
            PANIC("unreachable");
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
        "lw t0, 16(a1)\n"       // t0 = to->page_table (physical address)
        "srli t0, t0, 12\n"     // t0 = page table PPN
        "lui t1, 0x80000\n"     // t1 = SATP_SV32 (1 << 31)
        "or t0, t0, t1\n"       // t0 = satp value
        "csrw satp, t0\n"
        "sfence.vma\n"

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
    static struct process proc_table_storage[PROC_MAX];
    for (int i = 0; i < PROC_MAX; i++) {
        if (proc_table[i] == NULL) {
            struct process *proc = &proc_table_storage[i];
            proc->pid = proc_count++;
            proc->state = PROC_RUNNABLE;
            proc->page_table = (uint32_t *) alloc_pages(1);
            for (uint32_t paddr = (uint32_t) __kernel_base;
                 paddr < (uint32_t) __stack_top; paddr += PAGE_SIZE)
                map_page(proc->page_table, paddr, paddr, PAGE_R | PAGE_W | PAGE_X);

            // ユーザーイメージをコピーしてユーザーページにマッピングする
            for (uint32_t off = 0; off < image_size; off += PAGE_SIZE) {
                uint32_t page = alloc_pages(1);
                uint32_t remaining = image_size - off;
                uint32_t copy_size = PAGE_SIZE <= remaining ? PAGE_SIZE : remaining;
                memcpy((void *) page, image + off, copy_size);
                map_page(proc->page_table, USER_BASE + off, page,
                         PAGE_U | PAGE_R | PAGE_W | PAGE_X);
            }

            proc->ra = (uint32_t) user_entry;
            proc->sp = (uint32_t) &proc->stack[sizeof(proc->stack) / 4];
            proc_table[i] = proc;
            return proc;
        }
    }
    return NULL;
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
