/* armfast.c - mGBA's ARM core (src/arm/arm.c, included whole) with a quicker way through the one loop Aria's processor time goes into: the sound engine's mixer.
 *
 * In a busy room a quarter of all instructions are the mixer's inner loop in work RAM, one sample of one instrument at a time. mix() does what those instructions do,
 * to the same registers, flags, memory and cycle counts, and only as far as nothing else is due; anything out of the ordinary is left to the instructions themselves.
 * tests/ctr/core_same.py compares whole save states with and without it. The loop is known by where it is and by a checksum of its code. */
#include <stddef.h>
#define ARMRunLoop ARMRunLoop_plain
#include "arm/arm.c"
#undef ARMRunLoop
#include <mgba/internal/gba/gba.h>

int fast_core = 3;                                                       /* 1: the mixer, 2: block copies; 0: mGBA's own way, for the tests */

#define MIX_AT 0x03002B70u                                               /* the inner loop's first instruction (RAM-MAP.md) */
#define MIX_WORDS 23                                                     /* from the load before it to the branch at its end */
#define MIX_SUM 0xF5F42181u

static uint32_t mix_sum(const uint32_t *w) { uint32_t h = 2166136261u; for (int i = 0; i < MIX_WORDS; i++) h = (h ^ w[i]) * 16777619u; return h; }
uint32_t fast_mix_sum(const struct GBA *gba) { return mix_sum(gba->memory.iwram + ((MIX_AT - 4) & 0x7FFF) / 4); }
static uint32_t mix_is = MIX_SUM;
void fast_mix_expect(uint32_t sum) { mix_is = sum; }

static inline int mul_wait(uint32_t r) { r ^= (int32_t)r >> 31; return !(r & 0xFFFFFF00) ? 1 : !(r & 0xFFFF0000) ? 2 : !(r & 0xFF000000) ? 3 : 4; }

/* at MIX_AT: as many samples as fit before the next event. 0: none, the instructions have to do it */
static __attribute__((noinline)) int mix(struct ARMCore *cpu) {
	struct GBA *gba = (struct GBA *)cpu->master;
	struct GBAMemory *m = &gba->memory;
	uint32_t *code = m->iwram + ((MIX_AT - 4) & 0x7FFF) / 4;
	if (cpu->memory.activeSeqCycles32 || cpu->memory.activeNonseqCycles32 || mix_sum(code) != mix_is) return 0;
	int32_t *g = cpu->gprs;
	uint32_t r0 = g[0], r1 = g[1], r3 = g[3], r5 = g[5], r6 = g[6], r9 = g[9], ip = g[12], lr = g[14]; int32_t r2 = g[2], r8 = g[8];
	const uint32_t sl = g[10], r4 = g[4], size = m->romSize; const int8_t *rom = (const int8_t *)m->rom;
	const int wait = m->waitstatesNonseq16[r3 >> BASE_OFFSET & 15];
	if (r3 - GBA_BASE_ROM0 >= 0x05000000 - 0x100000) return 0;              /* the sample is in the cartridge */
	const int oc = gbx_overclock; int rem = gbx_oc_rem, done = 0; int32_t cycles = cpu->cycles, end = cpu->nextEvent;
	int flags = -1, out = 0;                                                /* flags: N Z C V as the last instruction leaves them */
	for (;;) {
		uint32_t a9 = lr * r1, b9 = r0 + ((int32_t)a9 >> 23), nip = (sl * b9) & ~0x00FF0000u, n6 = nip + (r6 >> 8 | r6 << 24), nlr = lr + r4, step = nlr >> 23;
		uint32_t n0 = r0, n1 = r1, n3 = r3, n9 = step; int32_t n2 = r2; int c = 8 + mul_wait(r1) + mul_wait(b9);
		if (!step) c += 2;
		else {
			nlr &= ~0x3F800000u; n2 = r2 - (int32_t)step; if (n2 <= 0 || (int32_t)step < 0) break;   /* the instrument's end */
			n9 = step - 1; c += 8;
			if (!n9) n0 = r0 + r1;
			else { n3 += n9; if ((n3 & 0x1FFFFFF) >= size) break; n0 = rom[n3 & 0x1FFFFFF]; c += wait + 2; }
			n3++; if ((n3 & 0x1FFFFFF) >= size) break;
			n1 = (uint32_t)(int32_t)rom[n3 & 0x1FFFFFF] - n0; c += wait + 2;
		}
		uint32_t n5 = r5 + 0x40000000u; int32_t n8 = r8; uint32_t at = 0; int carry = n5 < r5;
		int nf = (n5 >> 31) << 3 | !n5 << 2 | carry << 1 | (int)((~(r5 ^ 0x40000000u) & (r5 ^ n5)) >> 31);
		c += 2;                                                             /* adds, bcc */
		if (!carry) c += 2;
		else {
			at = n5; if ((at >> 24) != 3) break;
			n5 += 4; n8 = r8 - 4; nf = ((uint32_t)n8 >> 31) << 3 | !n8 << 2 | ((uint32_t)r8 >= 4) << 1 | (int)(((r8 ^ 4) & (r8 ^ n8)) >> 31 & 1);
			c += 4;                                                         /* str, subs, bgt */
			if (n8 > 0) { c += 2 + 3; if ((n5 >> 24) != 3) break; }
		}
		int32_t to = oc ? cycles + ((c + rem) >> 1) : cycles + c;
		if (to >= end) break;                                               /* strictly: at half cycles an instruction can take none */
		if (oc) rem = (c + rem) & 1;
		cycles = to; done = 1; flags = nf;
		r0 = n0; r1 = n1; r2 = n2; r3 = n3; r5 = n5; r6 = n6; r8 = n8; r9 = n9; ip = nip; lr = nlr;
		if (carry) {
			m->iwram[(at & 0x7FFC) / 4] = r6;
			if (n8 <= 0) { out = 1; break; }
			r6 = m->iwram[(r5 & 0x7FFC) / 4]; if (r5 & 3) { int s = (r5 & 3) * 8; r6 = r6 >> s | r6 << (32 - s); }
		}
	}
	if (!done) return 0;
	g[0] = r0; g[1] = r1; g[2] = r2; g[3] = r3; g[5] = r5; g[6] = r6; g[8] = r8; g[9] = r9; g[12] = ip; g[14] = lr;
	cpu->cpsr.n = flags >> 3 & 1; cpu->cpsr.z = flags >> 2 & 1; cpu->cpsr.c = flags >> 1 & 1; cpu->cpsr.v = flags & 1;
	cpu->cycles = cycles; if (oc) gbx_oc_rem = rem;
	if (out) {                                                              /* on to what follows the loop */
		uint32_t pc = MIX_AT + 0x54; cpu->prefetch[0] = m->iwram[(pc & 0x7FFF) / 4]; cpu->prefetch[1] = m->iwram[((pc + 4) & 0x7FFF) / 4]; g[ARM_PC] = pc + 4;
	}
	return 1;
}

void ARMRunLoop(struct ARMCore *cpu) {
	if (cpu->executionMode == MODE_THUMB) {
		if (gbx_overclock) while (cpu->cycles < cpu->nextEvent) GBX_STEP(ThumbStep);
		else while (cpu->cycles < cpu->nextEvent) ThumbStep(cpu);
	} else {
		while (cpu->cycles < cpu->nextEvent) {
			if (cpu->gprs[ARM_PC] == (int32_t)(MIX_AT + 4) && (fast_core & 1) && mix(cpu)) continue;
			GBX_STEP(ARMStep);
		}
	}
	cpu->irqh.processEvents(cpu);
}
