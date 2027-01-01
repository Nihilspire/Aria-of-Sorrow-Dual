/* dmafast.c - mGBA's DMA (src/gba/dma.c, included whole) with block copies done in blocks.
 *
 * mGBA moves one unit at a time, each as an event of its own: taken off the list, put back, sorted in. The game moves some 4,000 units a frame. Where the rest of a copy
 * goes from ordinary memory to ordinary memory and nothing else is due before its units would have been moved, they are moved here in one go, with the same times kept.
 * The first and the last unit, and everything else (the sound's queue, registers, colours), go mGBA's own way. tests/ctr/core_same.py compares whole save states. */
#define GBADMAInit GBADMAInit_plain
#include "gba/dma.c"
#undef GBADMAInit

extern int fast_core;

static void block(struct GBA *gba) {
	struct GBAMemory *m = &gba->memory; struct mTiming *t = &gba->timing;
	if (m->activeDMA < 0 || t->reroot) return;
	struct GBADMA *d = &m->dma[m->activeDMA]; int left = d->nextCount & 0xFFFFF;
	if (d->nextCount == d->count || d->nextCount < 0 || left < 3) return;
	for (int i = 0; i < 4; i++) if (i != m->activeDMA && GBADMARegisterIsEnable(m->dma[i].reg) && m->dma[i].nextCount) return;
	const uint32_t width = 2 << GBADMARegisterGetWidth(d->reg); const int c = 2 + d->cycles; int n = left - 1;
	if (t->root) { int32_t room = (int32_t)(t->root->when - d->when) - 1; if (room < c) return; if (room / c < n) n = room / c; }
	uint32_t s = d->nextSource, o = d->nextDest; const int si = d->sourceOffset, oi = d->destOffset;
	uint32_t s1 = s + si * n, o1 = o + oi * n;                              /* where the unit after these goes: still in the same place */
	if (s >> 24 != s1 >> 24 || o >> 24 != o1 >> 24) return;
	const uint8_t *from; uint32_t smask; uint8_t *to; uint32_t omask; int kind = 0;
	switch (s >> 24) {
	case GBA_REGION_EWRAM: from = (const uint8_t *)m->wram; smask = GBA_SIZE_EWRAM - 1; break;
	case GBA_REGION_IWRAM: from = (const uint8_t *)m->iwram; smask = GBA_SIZE_IWRAM - 1; break;
	case GBA_REGION_ROM0: case GBA_REGION_ROM1: case GBA_REGION_ROM2:
		if ((s & 0x1FFFFFF) >= m->romSize || (s1 & 0x1FFFFFF) >= m->romSize) return;
		from = (const uint8_t *)m->rom; smask = GBA_SIZE_ROM0 - 1; break;
	default: return;
	}
	switch (o >> 24) {
	case GBA_REGION_EWRAM: to = (uint8_t *)m->wram; omask = GBA_SIZE_EWRAM - 1; break;
	case GBA_REGION_IWRAM: to = (uint8_t *)m->iwram; omask = GBA_SIZE_IWRAM - 1; break;
	case GBA_REGION_VRAM:
		if (gba->video.stallMask || (o & 0xFFFFFF) >= GBA_SIZE_VRAM || (o1 & 0xFFFFFF) >= GBA_SIZE_VRAM) return;
		to = (uint8_t *)gba->video.vram; omask = 0x1FFFF; kind = 1; break;
	case GBA_REGION_OAM: to = (uint8_t *)gba->video.oam.raw; omask = GBA_SIZE_OAM - 1; kind = 2; break;
	default: return;
	}
	struct GBAVideoRenderer *r = gba->video.renderer; uint32_t v = 0;
	if (width == 4) for (int i = 0; i < n; i++, s += si, o += oi) {
		v = *(const uint32_t *)(from + (s & smask & ~3u)); uint32_t *p = (uint32_t *)(to + (o & omask & ~3u));
		if (!kind) { *p = v; continue; }
		if (*p == v) continue;
		*p = v; uint32_t a = o & omask & ~3u;
		if (kind == 1) { r->writeVRAM(r, a + 2); r->writeVRAM(r, a); } else { r->writeOAM(r, a >> 1); r->writeOAM(r, (a >> 1) + 1); }
	} else {
		for (int i = 0; i < n; i++, s += si, o += oi) {
			v = *(const uint16_t *)(from + (s & smask & ~1u)); uint16_t *p = (uint16_t *)(to + (o & omask & ~1u));
			if (!kind) { *p = v; continue; }
			if (*p == v) continue;
			*p = v; uint32_t a = o & omask & ~1u;
			if (kind == 1) r->writeVRAM(r, a); else r->writeOAM(r, a >> 1);
		}
		v |= v << 16;
	}
	d->latch = v; gba->bus = v; d->nextSource = s; d->nextDest = o; d->nextCount -= n; d->when += (uint32_t)(c * n);
}

static void event_fast(struct mTiming *timing, void *context, uint32_t cyclesLate) {
	if (fast_core & 2) block(context);
	_dmaEvent(timing, context, cyclesLate);
}

void GBADMAInit(struct GBA *gba) {
	GBADMAInit_plain(gba);
	gba->memory.dmaEvent.callback = event_fast;
}
