/*
 * rv32im_iss: a small RV32IM instruction-set simulator, used to estimate
 * cycles per inference of bare-metal programs before they run on a real core.
 *
 * It is NOT a model of any particular core. It counts instruction classes and pipeline
 * events, then turns them into cycles for three generic core styles:
 *
 *   single  single-cycle core: every instruction 1 cycle
 *   pipe5   5-stage in-order, full forwarding, branches resolved in EX:
 *           +1 per load-use hazard, +2 per taken branch or jump
 *   multi   non-pipelined multi-cycle FSM core:
 *           ALU 4, load 5, store 4, branch 3, jump 4
 *
 * In all three, MUL costs MUL_CYCLES extra (default 0, i.e. a single-cycle
 * DSP multiplier) and DIV/REM cost 32 extra.
 *
 * Usage:  rv32im_iss [-m] [-q] [-M mul_cycles] program.bin
 *   -m  allow M-extension instructions (otherwise they trap: RV32I only)
 *   -q  quiet: one CSV line
 * The binary is loaded at address 0 and starts at 0.
 *
 * Program interface (stores to these addresses):
 *   0xF0000000  TOHOST  value written = exit code, simulation ends
 *   0xF0000004  MARK    1 = start counting, 2 = stop counting (adds to totals)
 *   0xF0000008  PUTC    low byte printed to stdout
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEM_SIZE (4u << 20)
#define TOHOST   0xF0000000u
#define MARK     0xF0000004u
#define PUTC     0xF0000008u

static uint8_t *mem;
static uint32_t x[32], pc;
static int allow_m;
static unsigned mul_cycles = 0;

typedef struct {
    uint64_t instret, alu, load, store, br_taken, br_not, jal, jalr, mul, div,
             loaduse;
} counters_t;

static counters_t cnt_run, cnt_win;   /* run = current window, win = summed windows */
static int counting;
static unsigned windows;

static void die(const char *msg)
{
    fprintf(stderr, "rv32im_iss: %s at pc=%08x\n", msg, pc);
    exit(3);
}

static uint32_t ld32(uint32_t a)
{
    if (a & 3) die("misaligned 32-bit load");
    if (a >= MEM_SIZE) die("load out of range");
    uint32_t v; memcpy(&v, mem + a, 4); return v;
}
static uint32_t ld16(uint32_t a)
{
    if (a & 1) die("misaligned 16-bit load");
    if (a >= MEM_SIZE) die("load out of range");
    uint16_t v; memcpy(&v, mem + a, 2); return v;
}
static uint32_t ld8(uint32_t a)
{
    if (a >= MEM_SIZE) die("load out of range");
    return mem[a];
}

static int st(uint32_t a, uint32_t v, int bytes)
{
    if (a == TOHOST) return 1;
    if (a == MARK) {
        if (v == 1) { memset(&cnt_run, 0, sizeof cnt_run); counting = 1; }
        if (v == 2 && counting) {
            counting = 0; windows++;
            uint64_t *d = (uint64_t *)&cnt_win, *s = (uint64_t *)&cnt_run;
            for (size_t i = 0; i < sizeof cnt_win / 8; i++) d[i] += s[i];
        }
        return 0;
    }
    if (a == PUTC) { putchar((int)(v & 0xFF)); return 0; }
    if (a >= MEM_SIZE || (a & (unsigned)(bytes - 1))) die("bad store address");
    memcpy(mem + a, &v, (size_t)bytes);
    return 0;
}

/* Cycles for one window of counters in each core style. */
static void cycles(const counters_t *c, uint64_t *single, uint64_t *pipe5, uint64_t *multi)
{
    uint64_t ext = c->mul * mul_cycles + c->div * 32;
    *single = c->instret + ext;
    *pipe5  = c->instret + ext + c->loaduse + 2 * (c->br_taken + c->jal + c->jalr);
    *multi  = 4 * c->alu + 5 * c->load + 4 * c->store + 3 * (c->br_taken + c->br_not)
            + 4 * (c->jal + c->jalr) + 4 * (c->mul + c->div) + ext;
}

static inline int32_t sx(uint32_t v, int bits) { return (int32_t)(v << (32 - bits)) >> (32 - bits); }

int main(int argc, char **argv)
{
    int quiet = 0;
    const char *path = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-m")) allow_m = 1;
        else if (!strcmp(argv[i], "-q")) quiet = 1;
        else if (!strcmp(argv[i], "-M") && i + 1 < argc) mul_cycles = (unsigned)atoi(argv[++i]);
        else path = argv[i];
    }
    if (!path) { fprintf(stderr, "usage: rv32im_iss [-m] [-q] [-M n] prog.bin\n"); return 2; }

    mem = calloc(1, MEM_SIZE);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 2; }
    size_t n = fread(mem, 1, MEM_SIZE, f);
    fclose(f);
    if (n == 0) die("empty binary");

    int prev_load_rd = 0;      /* rd of the previous instruction if it was a load */
    uint32_t exit_code = 0;
    uint64_t total_instret = 0;

    for (;;) {
        uint32_t in = ld32(pc);
        uint32_t op = in & 0x7F, rd = (in >> 7) & 31, f3 = (in >> 12) & 7,
                 r1 = (in >> 15) & 31, r2 = (in >> 20) & 31, f7 = in >> 25;
        uint32_t a = x[r1], b = x[r2], npc = pc + 4, res = 0;
        int wr = 0, uses1 = 0, uses2 = 0, is_load = 0;
        counters_t *c = &cnt_run;

        switch (op) {
        case 0x37: res = in & 0xFFFFF000u; wr = 1; c->alu++; break;                 /* LUI */
        case 0x17: res = pc + (in & 0xFFFFF000u); wr = 1; c->alu++; break;          /* AUIPC */
        case 0x6F: {                                                                 /* JAL */
            int32_t imm = (int32_t)(((in >> 31) << 20) | (((in >> 12) & 0xFF) << 12) |
                                    (((in >> 20) & 1) << 11) | (((in >> 21) & 0x3FF) << 1));
            imm = sx((uint32_t)imm, 21);
            res = npc; wr = 1; npc = pc + (uint32_t)imm; c->jal++; break;
        }
        case 0x67:                                                                   /* JALR */
            res = npc; wr = 1; npc = (a + (uint32_t)sx(in >> 20, 12)) & ~1u; uses1 = 1; c->jalr++; break;
        case 0x63: {                                                                 /* branches */
            int32_t imm = (int32_t)(((in >> 31) << 12) | (((in >> 7) & 1) << 11) |
                                    (((in >> 25) & 0x3F) << 5) | (((in >> 8) & 0xF) << 1));
            imm = sx((uint32_t)imm, 13);
            int t;
            switch (f3) {
            case 0: t = a == b; break;
            case 1: t = a != b; break;
            case 4: t = (int32_t)a < (int32_t)b; break;
            case 5: t = (int32_t)a >= (int32_t)b; break;
            case 6: t = a < b; break;
            case 7: t = a >= b; break;
            default: die("bad branch");
            }
            if (t) { npc = pc + (uint32_t)imm; c->br_taken++; } else c->br_not++;
            uses1 = uses2 = 1; break;
        }
        case 0x03: {                                                                 /* loads */
            uint32_t ad = a + (uint32_t)sx(in >> 20, 12);
            switch (f3) {
            case 0: res = (uint32_t)sx(ld8(ad), 8); break;
            case 1: res = (uint32_t)sx(ld16(ad), 16); break;
            case 2: res = ld32(ad); break;
            case 4: res = ld8(ad); break;
            case 5: res = ld16(ad); break;
            default: die("bad load");
            }
            wr = 1; uses1 = 1; is_load = 1; c->load++; break;
        }
        case 0x23: {                                                                 /* stores */
            uint32_t ad = a + (uint32_t)sx(((in >> 25) << 5) | ((in >> 7) & 31), 12);
            int bytes = f3 == 0 ? 1 : f3 == 1 ? 2 : f3 == 2 ? 4 : 0;
            if (!bytes) die("bad store");
            uint32_t v = bytes == 4 ? b : bytes == 2 ? (b & 0xFFFF) : (b & 0xFF);
            uses1 = uses2 = 1; c->store++;
            if (st(ad, v, bytes)) { exit_code = b; total_instret++; goto done; }
            break;
        }
        case 0x13: {                                                                 /* OP-IMM */
            uint32_t imm = (uint32_t)sx(in >> 20, 12), sh = r2;
            switch (f3) {
            case 0: res = a + imm; break;
            case 1: res = a << sh; break;
            case 2: res = (int32_t)a < (int32_t)imm; break;
            case 3: res = a < imm; break;
            case 4: res = a ^ imm; break;
            case 5: res = (f7 & 0x20) ? (uint32_t)((int32_t)a >> sh) : a >> sh; break;
            case 6: res = a | imm; break;
            case 7: res = a & imm; break;
            }
            wr = 1; uses1 = 1; c->alu++; break;
        }
        case 0x33:                                                                   /* OP */
            uses1 = uses2 = 1; wr = 1;
            if (f7 == 1) {
                if (!allow_m) die("M-extension instruction on an RV32I build");
                int64_t sa = (int32_t)a, sb = (int32_t)b;
                uint64_t ua = a, ub = b;
                switch (f3) {
                case 0: res = a * b; break;
                case 1: res = (uint32_t)((sa * sb) >> 32); break;
                case 2: res = (uint32_t)((sa * (int64_t)ub) >> 32); break;
                case 3: res = (uint32_t)((ua * ub) >> 32); break;
                case 4: res = b == 0 ? 0xFFFFFFFFu : (a == 0x80000000u && b == 0xFFFFFFFFu) ? a
                              : (uint32_t)((int32_t)a / (int32_t)b); break;
                case 5: res = b == 0 ? 0xFFFFFFFFu : a / b; break;
                case 6: res = b == 0 ? a : (a == 0x80000000u && b == 0xFFFFFFFFu) ? 0
                              : (uint32_t)((int32_t)a % (int32_t)b); break;
                case 7: res = b == 0 ? a : a % b; break;
                }
                if (f3 < 4) c->mul++; else c->div++;
            } else {
                switch (f3) {
                case 0: res = (f7 & 0x20) ? a - b : a + b; break;
                case 1: res = a << (b & 31); break;
                case 2: res = (int32_t)a < (int32_t)b; break;
                case 3: res = a < b; break;
                case 4: res = a ^ b; break;
                case 5: res = (f7 & 0x20) ? (uint32_t)((int32_t)a >> (b & 31)) : a >> (b & 31); break;
                case 6: res = a | b; break;
                case 7: res = a & b; break;
                }
                c->alu++;
            }
            break;
        case 0x0F: c->alu++; break;                                                  /* FENCE */
        case 0x73:                                                                   /* ECALL/EBREAK/CSR */
            if (in == 0x00000073u) { exit_code = x[10]; total_instret++; goto done; }
            if (f3 == 2 && (in >> 20) == 0xC00) { res = (uint32_t)total_instret; wr = 1; c->alu++; break; }
            die("unsupported SYSTEM instruction");
            break;
        default: die("illegal instruction");
        }

        if (prev_load_rd && ((uses1 && r1 == (uint32_t)prev_load_rd) || (uses2 && r2 == (uint32_t)prev_load_rd)))
            c->loaduse++;
        prev_load_rd = (is_load && rd) ? (int)rd : 0;
        if (wr && rd) x[rd] = res;
        pc = npc;
        c->instret++;
        total_instret++;
        if (total_instret > 20000000000ull) die("instruction limit");
    }

done:;
    uint64_t s1, p5, mc;
    if (windows == 0) {           /* no MARK used: report the whole run */
        cnt_win = cnt_run; windows = 1;
    }
    cycles(&cnt_win, &s1, &p5, &mc);
    const counters_t *c = &cnt_win;
    if (quiet) {
        printf("%u,%llu,%llu,%llu,%llu,%llu\n", exit_code,
               (unsigned long long)(c->instret / windows), (unsigned long long)(s1 / windows),
               (unsigned long long)(p5 / windows), (unsigned long long)(mc / windows),
               (unsigned long long)(c->mul / windows));
    } else {
        printf("exit code        %u\n", exit_code);
        printf("windows          %u (numbers below are per window)\n", windows);
        printf("instructions     %llu\n", (unsigned long long)(c->instret / windows));
        printf("  alu %llu  load %llu  store %llu  branch %llu (taken %llu)  jump %llu\n",
               (unsigned long long)(c->alu / windows), (unsigned long long)(c->load / windows),
               (unsigned long long)(c->store / windows),
               (unsigned long long)((c->br_taken + c->br_not) / windows),
               (unsigned long long)(c->br_taken / windows),
               (unsigned long long)((c->jal + c->jalr) / windows));
        printf("  mul %llu  div %llu  load-use %llu\n", (unsigned long long)(c->mul / windows),
               (unsigned long long)(c->div / windows), (unsigned long long)(c->loaduse / windows));
        printf("cycles  single %llu  pipe5 %llu  multi %llu\n", (unsigned long long)(s1 / windows),
               (unsigned long long)(p5 / windows), (unsigned long long)(mc / windows));
    }
    return exit_code == 1 ? 0 : 1;
}
