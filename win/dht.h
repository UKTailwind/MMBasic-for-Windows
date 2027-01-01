/* A DHT's answer, read where the system may stop the program for some 50 microseconds at any moment: what was seen of it is noted with its
   times, and the 40 bits are then those that fit everything seen, if only one set does and its check byte is right.
   The answer: low 80, high 80, and for each bit low 51 and high 25 (a 0) or 73 (a 1); low 50 at the end. Nothing here but the arithmetic. */
typedef struct { int a, b; int8_t was, is; } DhtPart;           /* from a to b, in us, the level is not known; before it and after it */
typedef struct { DhtPart e[300]; int n, last, from, steps, found; int8_t level; uint64_t r; } Dht;
static void DhtBegin(Dht *d) { d->n = d->steps = d->found = 0; d->level = 1; d->last = -200; d->from = 0; }      /* (it may have begun before the first look) */
static int DhtLook(Dht *d, int x, int level, int y) {           /* a look, between x and y; 1: the answer is over (or none comes) */
    if((level != d->level || y - d->last > 7) && d->n < 300) { d->e[d->n++] = (DhtPart){d->last, y, d->level, (int8_t)level}; }
    if(level != d->level) { d->from = y; d->level = level; }
    d->last = x;
    return y - d->from > 400;
}
static int DhtAt(const Dht *d, int t) {                         /* the level at t; -1: not known */
    if(t < 0) return -1;
    for(int i = 0; i < d->n; i++) { if(t < d->e[i].a - 1) return d->e[i].was; if(t <= d->e[i].b + 1) return -1; }
    return d->level;
}
static int DhtIs(const Dht *d, int t, int level) { int l = DhtAt(d, t); return l < 0 || l == level; }
static int DhtNear(const Dht *d, int t, int level) {            /* where it changes to level, near t, if that was seen well; if not, t */
    for(int i = 0; i < d->n; i++) {
        const DhtPart *e = &d->e[i];
        if(e->b < t - 14 || e->is != level || e->was == level) continue;
        if(e->a > t + 14) break;
        if(e->b - e->a <= 8) return (e->a + e->b) / 2;
    }
    return t;
}
static void DhtBits(Dht *d, int t, int k, uint64_t r) {         /* bit k begins at t, when the level falls */
    int up;
    if(d->steps++ > 20000 || !DhtIs(d, t + 12, 0) || !DhtIs(d, t + 26, 0) || !DhtIs(d, t + 39, 0)) return;
    if(k == 40) {
        if(!DhtIs(d, t + 90, 1) || !DhtIs(d, t + 130, 1) || (((r >> 8) + (r >> 16) + (r >> 24) + (r >> 32)) & 255) != (r & 255)) return;
        if(d->found == 0) { d->found = 1; d->r = r; } else if(d->r != r) d->found = 2;
        return;
    }
    up = DhtNear(d, t + 51, 1);
    if(!DhtIs(d, up + 12, 1)) return;
    if(DhtIs(d, up + 37, 0) && DhtIs(d, up + 50, 0) && DhtIs(d, up + 62, 0)) DhtBits(d, DhtNear(d, up + 25, 0), k + 1, r << 1);
    if(DhtIs(d, up + 25, 1) && DhtIs(d, up + 37, 1) && DhtIs(d, up + 50, 1) && DhtIs(d, up + 60, 1)) DhtBits(d, DhtNear(d, up + 73, 0), k + 1, r << 1 | 1);
}
static int DhtRead(Dht *d, uint64_t *r) {                       /* 1: read */
    int i, j, t, tried = -100;
    for(i = 0; i < d->n && d->e[i].a < 400; i++) {              /* where the first bit begins: 82 after the answer's rise, 164 after its fall */
        const DhtPart *e = &d->e[i];
        if(e->was == e->is || e->b - e->a > 8) continue;
        for(j = e->is ? 82 : 0; j <= 164; j += 164) {
            t = DhtNear(d, (e->a + e->b) / 2 + j, 0);
            if(t - tried < 6 && tried - t < 6) continue;
            if(!DhtIs(d, t - 12, 1) || !DhtIs(d, t - 40, 1) || !DhtIs(d, t - 62, 1) || !DhtIs(d, t - 100, 0) || !DhtIs(d, t - 120, 0) || !DhtIs(d, t - 140, 0)) continue;
            tried = t;
            DhtBits(d, t, 0, 0);
        }
    }
    *r = d->r;
    return d->found == 1;
}
