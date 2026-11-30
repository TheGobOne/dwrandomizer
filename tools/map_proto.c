/* Throwaway prototype: compares map algorithms on encoded size and the land gate. Not part of any build.
 * gcc -O2 -o map_proto tools/map_proto.c && ./map_proto [seeds] [dump_seed]
 * The encoder copies map_encode's row RLE and row sharing but not optimize_map, so sizes run a little high.
 * The gate is the first test in map_generate_terrain: the 2 largest walkable landmasses hold size * 42 tiles.
 * Bridges, landmark placement and reachability are NOT run, so pass rates are an upper bound. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

enum { GRASS, DESERT, HILL, MOUNTAIN, WATER, TREES = 6, SWAMP };
#define N 120
#define BUDGET 2294
#define GATE (N * 42)

static uint8_t T[N][N];
static uint64_t rs;
static uint32_t rnd(void)
{
    rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
    return (uint32_t)(rs >> 11);
}
static int rr(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

/* ---- baseline: copy of the Continent code in map.c ---- */
static int fill_point(uint8_t **pts, int x, int y, int tile)
{
    if (x < 0 || y < 0 || x >= N || y >= N) return 0;
    while ((*pts)[0] <= 120) *pts += 2;
    (*pts)[0] = (uint8_t)x; (*pts)[1] = (uint8_t)y;
    T[y][x] = (uint8_t)tile;
    return tile == MOUNTAIN ? 2 : 1;
}
static void blob(int tile, int max_fill)
{
    uint8_t *pts, *p, *orig;
    int size, d, limit = 0, x, y;
    if (tile == MOUNTAIN) { limit = 1 << rr(0, 1); limit |= 4 << rr(0, 1); }
    orig = p = pts = malloc((size_t)max_fill * 4 + 1);
    memset(p, 0xff, (size_t)max_fill * 4 + 1);
    p[0] = (uint8_t)rr(0, N - 1); p[1] = (uint8_t)rr(0, N - 1);
    size = rr(max_fill / 4, max_fill);
    while (size > 0) {
        x = p[0]; y = p[1];
        d = rr(0, 15);
        if (tile == MOUNTAIN) d &= limit;
        if (d & 8) size -= fill_point(&pts, x - 1, y, tile);
        if (d & 4) size -= fill_point(&pts, x + 1, y, tile);
        if (d & 2) size -= fill_point(&pts, x, y - 1, tile);
        if (d & 1) size -= fill_point(&pts, x, y + 1, tile);
        if (p[2] < 120) p += 2; else break;
    }
    free(orig);
}
static void smooth(void)
{
    int x, y;
    for (x = 1; x < N - 1; x++)
        for (y = 0; y < N; y++)
            if (T[x - 1][y] == T[x + 1][y]) T[x][y] = T[x - 1][y];
}
static void river(void)
{
    int x, y, main, d;
    do { x = rr(0, N - 1); y = rr(0, N - 1); } while (T[x][y] != WATER);
    main = rr(0, 3);
    while (T[x][y] == WATER) {
        if (main == 0) y--; else if (main == 1) y++; else if (main == 2) x--; else x++;
        if (x < 0 || y < 0 || x >= N || y >= N) return;
    }
    while (T[x][y] != WATER || 1) {
        T[x][y] = WATER;
        d = rr(0, 3);
        if (d == (main ^ 1)) d ^= 1;
        if (d == 0) y--; else if (d == 1) y++; else if (d == 2) x--; else x++;
        if (x < 0 || y < 0 || x >= N || y >= N) break;
        if (T[x][y] == WATER) break;
    }
}
static void algo_blob(void)
{
    static const int tiles0[16] = { GRASS, GRASS, GRASS, SWAMP, DESERT, DESERT, HILL, MOUNTAIN,
        TREES, TREES, TREES, MOUNTAIN, WATER, WATER, WATER, SWAMP };
    int tiles[16], i, j, k, t;
    memcpy(tiles, tiles0, sizeof tiles);
    memset(T, WATER, sizeof T);
    for (i = 0; i < N / 10; i++) {
        for (k = 15; k > 0; k--) { j = rr(0, k); t = tiles[k]; tiles[k] = tiles[j]; tiles[j] = t; }
        for (j = 0; j < 16; j++) blob(tiles[j], N * (1 << (10 - i / 2)));
    }
    smooth();
    for (i = 0; i < 25; i++) river();
}

/* ---- value noise, integers only ---- */
static int H[N][N], M[N][N];
static void noise(int out[N][N], int cell, int amp)
{
    int gw = N / cell + 2, g[32][32], x, y, gx, gy, fx, fy, a, b;
    for (y = 0; y < gw; y++) for (x = 0; x < gw; x++) g[y][x] = rr(0, 255);
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) {
        gx = x / cell; gy = y / cell; fx = (x % cell) * 256 / cell; fy = (y % cell) * 256 / cell;
        /* smoothstep in integers, so the grid does not show */
        fx = fx * fx * (768 - 2 * fx) >> 16; fy = fy * fy * (768 - 2 * fy) >> 16;
        a = g[gy][gx] * (256 - fx) + g[gy][gx + 1] * fx;
        b = g[gy + 1][gx] * (256 - fx) + g[gy + 1][gx + 1] * fx;
        out[y][x] += ((a * (256 - fy) + b * fy) >> 16) * amp;
    }
}
static void height(int cell1)
{
    memset(H, 0, sizeof H);
    noise(H, cell1, 4); noise(H, cell1 / 2, 2); noise(H, cell1 / 4 > 2 ? cell1 / 4 : 2, 1);
}
/* the value below which the given share (per 1000) of tiles falls */
static int level(int a[N][N], int per1000)
{
    static int hist[256 * 8]; int i, x, y, acc = 0;
    memset(hist, 0, sizeof hist);
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) hist[a[y][x] / 7 > 2047 ? 2047 : a[y][x] / 7]++;
    for (i = 0; i < 2048; i++) { acc += hist[i]; if (acc * 1000 >= per1000 * N * N) return i * 7; }
    return 255 * 7;
}
static void algo_height(int moisture)
{
    int x, y, sea, hill, mtn, tree, dry, wet, h, m;
    height(30);
    sea = level(H, 330); hill = level(H, 800); mtn = level(H, 920);
    if (moisture) { memset(M, 0, sizeof M); noise(M, 30, 4); noise(M, 15, 2); dry = level(M, 200); wet = level(M, 700); }
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) {
        h = H[y][x];
        if (h < sea) { T[x][y] = WATER; continue; }
        T[x][y] = h >= mtn ? MOUNTAIN : h >= hill ? HILL : GRASS;
        if (T[x][y] != GRASS) continue;
        if (moisture) {
            m = M[y][x];
            T[x][y] = m < dry ? DESERT : m > wet ? (h < sea + 40 ? SWAMP : TREES) : GRASS;
        } else tree = 0, T[x][y] = (h - sea) % 9 == 99 ? TREES : GRASS; /* heightmap alone: grass only */
    }
    smooth();
}
/* heightmap with rivers that run downhill from mountains */
static void algo_rivers(void)
{
    int i, n, x, y, nx, ny, best, k, steps;
    static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
    algo_height(1);
    for (i = 0, n = 0; i < 20000 && n < 12; i++) {
        x = rr(0, N - 1); y = rr(0, N - 1);
        if (T[x][y] != MOUNTAIN && T[x][y] != HILL) continue;
        n++;
        for (steps = 0; steps < 400 && T[x][y] != WATER; steps++) {
            if (T[x][y] != MOUNTAIN) T[x][y] = WATER;
            best = -1; nx = x; ny = y;
            for (k = 0; k < 4; k++) {
                int ax = x + dx[k], ay = y + dy[k];
                if (ax < 0 || ay < 0 || ax >= N || ay >= N) continue;
                if (best < 0 || H[ay][ax] < best) { best = H[ay][ax]; nx = ax; ny = ay; }
            }
            if (best < 0 || (nx == x && ny == y)) break;
            if (H[ny][nx] >= H[y][x]) H[ny][nx] = H[y][x] - 1; /* carve through a dip */
            x = nx; y = ny;
        }
    }
}
/* cellular automata coast, land is plain grass */
static void algo_ca(void)
{
    static uint8_t a[N][N], b[N][N];
    int x, y, p, c, i, j;
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) a[y][x] = rr(0, 99) < 56;
    for (p = 0; p < 5; p++) {
        for (y = 0; y < N; y++) for (x = 0; x < N; x++) {
            for (c = 0, i = -1; i <= 1; i++) for (j = -1; j <= 1; j++)
                if ((i || j) && y + i >= 0 && y + i < N && x + j >= 0 && x + j < N) c += a[y + i][x + j];
            b[y][x] = c >= 5;
        }
        memcpy(a, b, sizeof a);
    }
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) T[x][y] = a[y][x] ? GRASS : WATER;
}
/* Voronoi regions, 70 seeds, squared distances */
static void algo_voronoi(void)
{
    static const int kind[10] = { WATER, WATER, WATER, GRASS, GRASS, GRASS, TREES, DESERT, HILL, MOUNTAIN };
    int px[70], py[70], pt[70], i, x, y, best, d, bi;
    for (i = 0; i < 70; i++) { px[i] = rr(0, N - 1); py[i] = rr(0, N - 1); pt[i] = kind[rr(0, 9)]; }
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) {
        best = 1 << 30; bi = 0;
        for (i = 0; i < 70; i++) {
            d = (x - px[i]) * (x - px[i]) + (y - py[i]) * (y - py[i]);
            if (d < best) { best = d; bi = i; }
        }
        T[x][y] = (uint8_t)pt[bi];
    }
}

/* ---- measurement ---- */
static int encoded_size(void)
{
    static uint8_t row[N][N]; int len[N], y, x, k, total = 0, run, cur;
    for (y = 0; y < N; y++) {
        len[y] = 0; run = 0; cur = T[0][y];
        for (x = 1; x < N; x++) {
            if (T[x][y] == cur && run < 15) run++;
            else { row[y][len[y]++] = (uint8_t)(cur << 4 | run); cur = T[x][y]; run = 0; }
        }
        row[y][len[y]++] = (uint8_t)(cur << 4 | run);
        for (k = 0; k < y; k++) if (len[k] == len[y] && !memcmp(row[k], row[y], (size_t)len[y])) break;
        if (k == y) total += len[y];
    }
    return total;
}
static int walk(int t) { return t != WATER && t != MOUNTAIN && t != 5; }
static int top2(void)
{
    static uint8_t seen[N][N]; static int st[N * N * 2][2];
    int x, y, sz, sp, a = 0, b = 0;
    memset(seen, 0, sizeof seen);
    for (y = 0; y < N; y++) for (x = 0; x < N; x++) {
        if (seen[x][y] || !walk(T[x][y])) continue;
        sz = 0; sp = 0; st[sp][0] = x; st[sp++][1] = y; seen[x][y] = 1;
        while (sp) {
            int cx = st[--sp][0], cy = st[sp][1], k;
            static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            sz++;
            for (k = 0; k < 4; k++) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (nx < 0 || ny < 0 || nx >= N || ny >= N || seen[nx][ny] || !walk(T[nx][ny])) continue;
                seen[nx][ny] = 1; st[sp][0] = nx; st[sp++][1] = ny;
            }
        }
        if (sz > a) { b = a; a = sz; } else if (sz > b) b = sz;
    }
    return a + b;
}
static void dump(const char *name, uint64_t seed)
{
    static const char ch[] = ".:^M~#T%";
    char fn[64]; FILE *f; int x, y;
    snprintf(fn, sizeof fn, "map_%s_%llu.txt", name, (unsigned long long)seed);
    f = fopen(fn, "w");
    for (y = 0; y < N; y++) { for (x = 0; x < N; x++) fputc(ch[T[x][y] & 7], f); fputc('\n', f); }
    fclose(f);
}

int main(int argc, char **argv)
{
    static const struct { const char *name; void (*f)(void); int arg; } algos[] = {
        { "blob", algo_blob, 0 }, { "height", NULL, 0 }, { "height_moist", NULL, 1 },
        { "height_rivers", algo_rivers, 0 }, { "ca", algo_ca, 0 }, { "voronoi", algo_voronoi, 0 }
    };
    int seeds = argc > 1 ? atoi(argv[1]) : 500, dumpseed = argc > 2 ? atoi(argv[2]) : 1, a, s;
    printf("%-14s %8s %8s %8s %8s %8s %8s\n", "algorithm", "med_size", "p90_size", "fit%", "gate%", "both%", "land_med");
    for (a = 0; a < 6; a++) {
        int *sz = malloc(sizeof(int) * (size_t)seeds), *ld = malloc(sizeof(int) * (size_t)seeds), fit = 0, gate = 0, both = 0;
        for (s = 1; s <= seeds; s++) {
            int e, l, i, j, t;
            rs = 0x9E3779B97F4A7C15ull * (uint64_t)s + 12345; for (i = 0; i < 10; i++) rnd();
            memset(T, WATER, sizeof T);
            if (a == 1) algo_height(0); else if (a == 2) algo_height(1); else algos[a].f();
            e = encoded_size(); l = top2();
            sz[s - 1] = e; ld[s - 1] = l;
            fit += e <= BUDGET; gate += l >= GATE; both += e <= BUDGET && l >= GATE;
            if (s == dumpseed) dump(algos[a].name, (uint64_t)s);
            (void)j; (void)t;
        }
        {   /* medians */
            int i, j, t;
            for (i = 1; i < seeds; i++) { t = sz[i]; for (j = i; j > 0 && sz[j - 1] > t; j--) sz[j] = sz[j - 1]; sz[j] = t; }
            for (i = 1; i < seeds; i++) { t = ld[i]; for (j = i; j > 0 && ld[j - 1] > t; j--) ld[j] = ld[j - 1]; ld[j] = t; }
        }
        printf("%-14s %8d %8d %7d%% %7d%% %7d%% %8d\n", algos[a].name, sz[seeds / 2], sz[seeds * 9 / 10],
            fit * 100 / seeds, gate * 100 / seeds, both * 100 / seeds, ld[seeds / 2]);
        free(sz); free(ld);
    }
    return 0;
}
