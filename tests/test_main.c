/* Birim testleri ve T1-T18 kabul testleri. Çalıştırma: make test
 * Proje klasöründen çalıştırılmalıdır (data/ okunur). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "csv.h"
#include "sort.h"

static int passed, failed;

#define ASSERT(cond)                                                      \
    do {                                                                  \
        if (cond) passed++;                                               \
        else {                                                            \
            failed++;                                                     \
            printf("KALDI %s:%d  %s\n", __func__, __LINE__, #cond);       \
        }                                                                 \
    } while (0)

/* Testlerde kullanılan sabitler */
#define G(day, hour) ((day) * DAY_MIN + (hour) * 60)
enum { S1 = 22010001, S2 = 22010002, S3 = 22010003, S4 = 22010004 };

/* Örnek veriyle, rezervasyonsuz bir kütüphane */
static void setup(Library *lib)
{
    if (!lib_init(lib) || !csv_load_static(lib, "data")) {
        fprintf(stderr, "data/ yüklenemedi; testleri proje klasöründen çalıştırın.\n");
        exit(1);
    }
}

static const char *code_of(Library *lib, int room)
{
    return lib_find_room(lib, room)->code;
}

/* ================= Temel yapılar ================= */

static void test_heap(void)
{
    MinHeap h;
    heap_init(&h);
    srand(1);
    for (int i = 0; i < 1000; i++) ASSERT(heap_push(&h, rand() % 500, i));
    HeapItem it;
    int prev = -1, count = 0;
    while (heap_pop(&h, &it)) {
        ASSERT(it.key >= prev);
        prev = it.key;
        count++;
    }
    ASSERT(count == 1000);
    ASSERT(!heap_peek(&h, &it));
    heap_free(&h);
}

static void test_queue_stack(void)
{
    Queue q;
    queue_init(&q);
    for (int i = 0; i < 100; i++) enqueue(&q, i);
    int v;
    for (int i = 0; i < 100; i++) ASSERT(dequeue(&q, &v) && v == i);       /* FIFO */
    ASSERT(queue_is_empty(&q) && !dequeue(&q, &v));
    enqueue(&q, 7);                                  /* boşaldıktan sonra tekrar kullanım */
    ASSERT(dequeue(&q, &v) && v == 7);
    queue_free(&q);

    Stack s;
    stack_init(&s);
    for (int i = 0; i < 100; i++) {
        Action a = { ACT_RESERVE, i };
        push(&s, a);
    }
    Action a;
    for (int i = 99; i >= 0; i--) ASSERT(pop(&s, &a) && a.res_id == i);    /* LIFO */
    ASSERT(!pop(&s, &a));
    stack_free(&s);
}

/* ================= AVL aralık ağacı ================= */

static void test_avl_random(void)
{
    enum { N = 10000, DEL = 5000 };
    static int start[N], end[N], alive[N];
    ITNode *root = NULL;
    srand(2);
    for (int i = 0; i < N; i++) {
        start[i] = rand() % 100000;
        end[i] = start[i] + 1 + rand() % 50;
        alive[i] = 1;
        root = it_insert(root, start[i], end[i], i);
    }
    ASSERT(it_is_valid(root) && it_size(root) == N);

    for (int deleted = 0; deleted < DEL; ) {
        int i = rand() % N;
        if (!alive[i]) continue;
        root = it_delete(root, start[i], i);
        alive[i] = 0;
        deleted++;
    }
    ASSERT(it_is_valid(root) && it_size(root) == N - DEL);

    /* Ağaç sorgusu doğrusal taramayla aynı sonucu vermeli */
    int mismatch = 0;
    for (int k = 0; k < 10000; k++) {
        int qs = rand() % 101000, qe = qs + 1 + rand() % 30;
        int count = 0;
        for (int i = 0; i < N; i++)
            if (alive[i] && start[i] < qe && qs < end[i]) count++;
        int found = it_find_overlap(root, qs, qe);
        if ((found >= 0) != (count > 0)) mismatch++;
        if (found >= 0 && !(alive[found] && start[found] < qe && qs < end[found])) mismatch++;
        if (it_count_overlaps(root, qs, qe) != count) mismatch++;
    }
    ASSERT(mismatch == 0);
    it_free(root);
}

static void test_avl_sorted_height(void)
{
    ITNode *root = NULL;
    int n = 100000;
    for (int i = 0; i < n; i++) root = it_insert(root, i, i + 1, i);
    ASSERT(it_is_valid(root));
    ASSERT(it_height(root) <= 1.44 * log2(n));
    it_free(root);
    ASSERT(it_height(NULL) == -1);
}

/* ================= Sıralama ve arama ================= */

typedef struct { int key, order; } Rec;

static int cmp_rec(const void *a, const void *b)
{
    int x = ((const Rec *)a)->key, y = ((const Rec *)b)->key;
    return (x > y) - (x < y);
}

static void test_sort(void)
{
    enum { N = 2000 };
    static Rec rec[N];
    static void *a[N];
    void (*const sorts[])(void **, int, cmp_fn) = { merge_sort, quick_sort, heap_sort, bubble_sort };
    srand(3);
    /* 0: rastgele, 1: sıralı, 2: ters sıralı, 3: çok tekrarlı, 4: hepsi aynı */
    for (int kind = 0; kind < 5; kind++) {
        long sum = 0;
        for (int i = 0; i < N; i++) {
            rec[i].key = kind == 0 ? rand() % 100000 : kind == 1 ? i : kind == 2 ? N - i
                       : kind == 3 ? rand() % 5 : 42;
            rec[i].order = i;
            sum += rec[i].key;
        }
        for (int s = 0; s < 4; s++) {
            for (int i = 0; i < N; i++) a[i] = &rec[i];
            sorts[s](a, N, cmp_rec);
            int ordered = 1, stable = 1;
            long after = 0;
            for (int i = 0; i < N; i++) {
                const Rec *r = a[i], *p = i ? a[i - 1] : NULL;
                after += r->key;
                if (p && p->key > r->key) ordered = 0;
                if (p && p->key == r->key && p->order > r->order) stable = 0;
            }
            ASSERT(ordered && after == sum);
            if (s == 0) ASSERT(stable);              /* merge sort kararlı olmalı */
        }
    }
}

static void test_search(void)
{
    static Rec rec[1000];
    static void *a[1000];
    for (int i = 0; i < 1000; i++) {
        rec[i].key = i * 2;
        a[i] = &rec[i];
    }
    int bad = 0;
    for (int k = -1; k <= 2000; k++) {
        Rec key = { k, 0 };
        int expect = (k >= 0 && k < 2000 && k % 2 == 0) ? k / 2 : -1;
        if (binary_search(a, 1000, &key, cmp_rec) != expect) bad++;
        if (linear_search(a, 1000, &key, cmp_rec) != expect) bad++;
    }
    ASSERT(bad == 0);
    ASSERT(binary_search(a, 0, &rec[0], cmp_rec) == -1);
}

/* ================= Graf ================= */

static void test_graph_lab(void)
{
    Graph *g = graph_create();
    int A = graph_add_node(g, "A"), B = graph_add_node(g, "B"),
        C = graph_add_node(g, "C"), D = graph_add_node(g, "D");
    graph_add_edge(g, A, B, 4);
    graph_add_edge(g, A, C, 2);
    graph_add_edge(g, A, D, 5);
    graph_add_edge(g, B, D, 1);
    graph_add_edge(g, C, D, 3);
    int dist[4], prev[4];
    dijkstra_heap(g, A, dist, prev);
    ASSERT(dist[A] == 0 && dist[B] == 4 && dist[C] == 2 && dist[D] == 5);
    dijkstra_array(g, A, dist, prev);
    ASSERT(dist[A] == 0 && dist[B] == 4 && dist[C] == 2 && dist[D] == 5);
    graph_free(g);
}

static void test_graph_random(void)
{
    srand(4);
    for (int t = 0; t < 20; t++) {
        enum { V = 200 };
        Graph *g = graph_create();
        for (int i = 0; i < V; i++) graph_add_node(g, "n");
        for (int i = 0; i < 300; i++)                /* seyrek: kopuk parçalar da oluşur */
            graph_add_edge(g, rand() % V, rand() % V, 1 + rand() % 100);
        int d1[V], d2[V], p1[V], p2[V], hops[V], order[V];
        dijkstra_heap(g, 0, d1, p1);
        dijkstra_array(g, 0, d2, p2);
        bfs(g, 0, hops, p2);
        int bad = 0, reach = 0;
        for (int i = 0; i < V; i++) {
            if (d1[i] != d2[i]) bad++;
            if ((hops[i] < 0) != (d1[i] == GRAPH_INF)) bad++;
            if (hops[i] >= 0) reach++;
        }
        ASSERT(bad == 0);
        ASSERT(dfs(g, 0, order) == reach);
        graph_free(g);
    }
}

/* ================= Kabul testleri ================= */

/* T1-T3, T8: rezervasyon, çakışma, bitişik aralık, sahiplik */
static void test_T1_T2_T3_T8(void)
{
    Library lib;
    setup(&lib);
    int id;
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 10), G(1, 12), &id) == OK);              /* T1 */
    ASSERT(lib_reserve(&lib, S2, 1, G(1, 11), G(1, 12), NULL) == ERR_CONFLICT);   /* T2 */
    ASSERT(lib_reserve(&lib, S2, 1, G(1, 12), G(1, 13), NULL) == OK);             /* T3 */
    ASSERT(lib_cancel(&lib, S2, id) == ERR_NOT_OWNER);                            /* T8 */
    ASSERT(lib_cancel(&lib, S1, 99) == ERR_NOT_FOUND);
    lib_free(&lib);
}

/* T4-T7, T10: kural hataları */
static void test_T4_T5_T6_T7_T10(void)
{
    Library lib;
    setup(&lib);
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 10), G(1, 14), NULL) == ERR_DURATION);   /* T4 */
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 21), G(1, 23), NULL) == ERR_HOURS);      /* T5 */
    ASSERT(lib_reserve(&lib, S1, 1, G(8, 10), G(8, 11), NULL) == ERR_TOO_FAR);    /* T6 */
    ASSERT(lib_reserve(&lib, S1, 1, G(7, 10), G(7, 11), NULL) == OK);             /* sınır */
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 9), G(1, 11), NULL) == OK);
    ASSERT(lib_reserve(&lib, S1, 2, G(1, 14), G(1, 16), NULL) == ERR_DAILY_LIMIT);/* T7 */
    ASSERT(lib_reserve(&lib, S1, 2, G(1, 14), G(1, 15), NULL) == OK);             /* tam 3 saat */
    ASSERT(lib_reserve(&lib, 99999999, 1, G(1, 15), G(1, 16), NULL) == ERR_NO_STUDENT); /* T10 */
    ASSERT(lib_reserve(&lib, S2, 99, G(1, 15), G(1, 16), NULL) == ERR_NO_ROOM);
    lib_advance_time(&lib, G(1, 12), NULL);
    ASSERT(lib_reserve(&lib, S2, 1, G(1, 11), G(1, 12), NULL) == ERR_PAST);
    ASSERT(lib_advance_time(&lib, G(0, 8), NULL) == -1);                          /* geri alınamaz */
    lib_free(&lib);
}

/* Süre ve açık saat kuralları tek başına (menüdeki en yakın oda önerisi de kullanır) */
static void test_check_slot(void)
{
    ASSERT(lib_check_slot(G(1, 10), G(1, 11)) == OK);
    ASSERT(lib_check_slot(G(1, 8), G(1, 11)) == OK);                  /* açılış, 3 saat */
    ASSERT(lib_check_slot(G(1, 19), G(1, 22)) == OK);                 /* kapanışta biter */
    ASSERT(lib_check_slot(G(1, 23), G(1, 24)) == ERR_HOURS);          /* kapalı saat */
    ASSERT(lib_check_slot(G(1, 7), G(1, 8)) == ERR_HOURS);
    ASSERT(lib_check_slot(G(1, 21), G(1, 23)) == ERR_HOURS);          /* kapanışı aşar */
    ASSERT(lib_check_slot(G(1, 10) + 30, G(1, 11) + 30) == ERR_HOURS);/* tam saat değil */
    ASSERT(lib_check_slot(G(1, 10), G(1, 14)) == ERR_DURATION);
    ASSERT(lib_check_slot(G(1, 10), G(1, 10) + 30) == ERR_DURATION);
    ASSERT(lib_check_slot(G(1, 10), G(1, 10)) == ERR_DURATION);
}

static void test_T9_checkin(void)
{
    Library lib;
    setup(&lib);
    int a, b;
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &a);
    lib_reserve(&lib, S2, 2, G(1, 10), G(1, 11), &b);
    ASSERT(lib_checkin(&lib, S1, a, code_of(&lib, 1)) == ERR_CHECKIN_WINDOW);     /* erken */
    lib_advance_time(&lib, G(1, 10) + 10, NULL);
    ASSERT(lib_checkin(&lib, S2, b, "XXXX") == ERR_BAD_CODE);
    ASSERT(lib_checkin(&lib, S1, a, code_of(&lib, 1)) == OK);
    ASSERT(lib_checkin(&lib, S1, a, code_of(&lib, 1)) == ERR_STATE);              /* ikinci kez */
    lib_advance_time(&lib, G(1, 10) + 16, NULL);
    ASSERT(lib_checkin(&lib, S2, b, code_of(&lib, 2)) == ERR_CHECKIN_WINDOW);
    ASSERT(lib.res[a].status == RES_CHECKED_IN && lib.res[b].status == RES_NO_SHOW);
    lib_free(&lib);
}

static void test_T11_T12_waitlist(void)
{
    Library lib;
    setup(&lib);
    int id;
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 12), &id);
    ASSERT(lib_join_waitlist(&lib, S2, 1, G(1, 10), G(1, 12)) == OK);
    ASSERT(lib_join_waitlist(&lib, S2, 1, G(1, 10), G(1, 12)) == ERR_STATE);      /* tekrar */
    ASSERT(lib_join_waitlist(&lib, S3, 1, G(1, 10), G(1, 12)) == OK);
    ASSERT(lib_join_waitlist(&lib, S3, 2, G(1, 10), G(1, 12)) == ERR_NOT_FULL);   /* T12 */
    ASSERT(lib_cancel(&lib, S1, id) == OK);                                       /* T11 */
    ASSERT(lib.nres == 2 && lib.res[1].student_no == S2 && lib.res[1].status == RES_ACTIVE);
    ASSERT(lib_find_room(&lib, 1)->waitlist.cnt == 1);       /* S3 sırada kaldı (FIFO) */
    ASSERT(lib_cancel(&lib, S2, 1) == OK);
    ASSERT(lib.nres == 3 && lib.res[2].student_no == S3);
    ASSERT(it_size(lib_find_room(&lib, 1)->tree) == 1);
    lib_free(&lib);
}

static void test_waitlist_own_slot(void)
{
    Library lib;
    setup(&lib);
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), NULL);
    ASSERT(lib_join_waitlist(&lib, S1, 1, G(1, 10), G(1, 11)) == ERR_STATE);
    ASSERT(lib_find_room(&lib, 1)->waitlist.cnt == 0);
    lib_free(&lib);
}

/* Öğrenci aynı saatte iki farklı odada olamaz */
static void test_busy_elsewhere(void)
{
    Library lib;
    setup(&lib);
    int id;
    /* Günlük toplam 3 saatin altında tutulur; yoksa önce ERR_DAILY_LIMIT döner */
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id) == OK);
    ASSERT(lib_reserve(&lib, S1, 2, G(1, 10), G(1, 12), NULL) == ERR_BUSY);      /* kısmi çakışma */
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), NULL) == ERR_CONFLICT);  /* aynı oda: oda dolu */
    ASSERT(lib_reserve(&lib, S1, 2, G(1, 11), G(1, 12), NULL) == OK);            /* bitişik aralık serbest */
    ASSERT(lib_reserve(&lib, S2, 2, G(1, 10), G(1, 11), NULL) == OK);            /* başka öğrenci etkilenmez */

    /* Başka odada meşgulken dolu bir odanın bekleme listesine de giremez */
    ASSERT(lib_join_waitlist(&lib, S1, 2, G(1, 10), G(1, 11)) == ERR_BUSY);
    ASSERT(lib_find_room(&lib, 2)->waitlist.cnt == 0);

    /* İptalden sonra yer açılır */
    ASSERT(lib_cancel(&lib, S1, id) == OK);
    ASSERT(lib_join_waitlist(&lib, S1, 2, G(1, 10), G(1, 11)) == OK);
    lib_free(&lib);

    /* Bekleme listesi: sırada beklerken başka oda alan öğrenciye yer verilmez */
    setup(&lib);
    int s2_res;
    lib_reserve(&lib, S2, 2, G(1, 10), G(1, 11), &s2_res);
    ASSERT(lib_join_waitlist(&lib, S1, 2, G(1, 10), G(1, 11)) == OK);
    ASSERT(lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), NULL) == OK);
    ASSERT(lib_cancel(&lib, S2, s2_res) == OK);
    ASSERT(lib_find_room(&lib, 2)->tree == NULL);            /* S1'e verilmedi */
    ASSERT(lib_find_room(&lib, 2)->waitlist.cnt == 1);       /* zamanı geçmediği için sırada */

    lib_free(&lib);

    /* Geri al da aynı kurala uyar: iptal geri alınırken öğrenci başka odadaysa reddedilir */
    setup(&lib);
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id);       /* A */
    lib_cancel(&lib, S1, id);                                /* A iptal */
    lib_reserve(&lib, S2, 2, G(1, 10), G(1, 11), &s2_res);   /* B */
    ASSERT(lib_join_waitlist(&lib, S1, 2, G(1, 10), G(1, 11)) == OK);
    ASSERT(lib_cancel(&lib, S2, s2_res) == OK);              /* oda 2 bekleyen S1'e verilir */
    ASSERT(lib_find_room(&lib, 2)->tree != NULL);
    ASSERT(lib_undo(&lib) == ERR_CONFLICT);                  /* B'nin iptali: oda 2 artık S1'de */
    ASSERT(lib_undo(&lib) == ERR_STATE);                     /* B zaten iptal */
    ASSERT(lib_undo(&lib) == ERR_BUSY);                      /* A'yı geri getirmek: S1 oda 2'de */
    ASSERT(lib.res[id].status == RES_CANCELLED);
    ASSERT(lib_find_room(&lib, 1)->tree == NULL);
    lib_free(&lib);
}

static void test_T13_noshow(void)
{
    Library lib;
    setup(&lib);
    int id;
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id);
    ASSERT(lib_advance_time(&lib, G(1, 10) + 15, NULL) == 0);    /* 15. dakika hâlâ geçerli */
    ASSERT(lib_advance_time(&lib, G(1, 10) + 16, NULL) == 1);
    ASSERT(lib.res[id].status == RES_NO_SHOW);
    ASSERT(lib_find_room(&lib, 1)->tree == NULL);
    lib_free(&lib);
}

static void test_T14_ban(void)
{
    Library lib;
    setup(&lib);
    for (int day = 1; day <= 3; day++)
        ASSERT(lib_reserve(&lib, S1, 1, G(day, 10), G(day, 11), NULL) == OK);
    lib_advance_time(&lib, G(2, 12), NULL);
    Student *s = lib_find_student(&lib, S1);
    ASSERT(s->noshow_count == 2 && s->banned_until == 0);
    int now = G(3, 10) + 16;
    lib_advance_time(&lib, now, NULL);
    ASSERT(s->noshow_count == 3 && s->banned_until == now + 7 * DAY_MIN);
    ASSERT(lib_reserve(&lib, S1, 1, G(4, 10), G(4, 11), NULL) == ERR_BANNED);
    lib_advance_time(&lib, now + 7 * DAY_MIN, NULL);              /* ceza bitti */
    ASSERT(lib_reserve(&lib, S1, 1, G(11, 10), G(11, 11), NULL) == OK);
    lib_free(&lib);
}

static void test_T14_old_noshows_expire(void)
{
    Library lib;
    setup(&lib);
    int days[] = { 1, 2, 40 };                       /* üçüncüsü 30 günden sonra */
    for (int i = 0; i < 3; i++) {
        lib_advance_time(&lib, G(days[i], 8), NULL);
        lib_reserve(&lib, S1, 1, G(days[i], 10), G(days[i], 11), NULL);
        lib_advance_time(&lib, G(days[i], 11), NULL);
    }
    ASSERT(lib_find_student(&lib, S1)->noshow_count == 3);
    ASSERT(lib_find_student(&lib, S1)->banned_until == 0);
    lib_free(&lib);
}

static void test_T15_undo_redo(void)
{
    Library lib;
    setup(&lib);
    int id;
    ASSERT(lib_undo(&lib) == ERR_NOTHING && lib_redo(&lib) == ERR_NOTHING);
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id);
    ASSERT(lib.res[id].status == RES_ACTIVE);
    ASSERT(lib_undo(&lib) == OK && lib.res[id].status == RES_CANCELLED);
    ASSERT(it_size(lib_find_room(&lib, 1)->tree) == 0);
    ASSERT(lib_redo(&lib) == OK && lib.res[id].status == RES_ACTIVE);
    ASSERT(it_size(lib_find_room(&lib, 1)->tree) == 1 && it_is_valid(lib_find_room(&lib, 1)->tree));

    /* iptali geri al / yinele */
    lib_cancel(&lib, S1, id);
    ASSERT(lib_undo(&lib) == OK && lib.res[id].status == RES_ACTIVE);
    ASSERT(lib_redo(&lib) == OK && lib.res[id].status == RES_CANCELLED);

    /* yeni işlem redo yığınını boşaltır */
    lib_undo(&lib);
    lib_reserve(&lib, S2, 2, G(1, 10), G(1, 11), NULL);
    ASSERT(lib_redo(&lib) == ERR_NOTHING);

    /* yinelenen rezervasyon heap'te iki kayıt taşısa da bir kez 'Gelinmedi' olur */
    ASSERT(lib_advance_time(&lib, G(1, 12), NULL) == 2);
    ASSERT(lib_undo(&lib) == ERR_STATE);
    lib_free(&lib);
}

static void test_T16_undo_rejected(void)
{
    Library lib;
    setup(&lib);
    int id;
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id);
    lib_cancel(&lib, S1, id);
    lib_reserve(&lib, S2, 1, G(1, 10), G(1, 11), NULL);   /* dilim başkasına verildi */
    ASSERT(lib_undo(&lib) == OK);                         /* S2'nin rezervasyonu geri alınır */
    ASSERT(lib_redo(&lib) == OK);
    lib_free(&lib);

    setup(&lib);                                          /* asıl senaryo: bekleme listesi */
    lib_reserve(&lib, S1, 1, G(1, 10), G(1, 11), &id);
    lib_join_waitlist(&lib, S2, 1, G(1, 10), G(1, 11));
    lib_cancel(&lib, S1, id);                             /* S2'ye otomatik verilir */
    ASSERT(lib_undo(&lib) == ERR_CONFLICT);
    ASSERT(lib.res[id].status == RES_CANCELLED);
    ASSERT(it_size(lib_find_room(&lib, 1)->tree) == 1);
    lib_free(&lib);
}

static void test_T17_nearest(void)
{
    Library lib;
    setup(&lib);
    int from = graph_find_node(lib.g, "GIRIS");
    RoomOption before[9], after[9];
    int n = lib_nearest_free_rooms(&lib, from, G(1, 10), G(1, 11), 1, before, 9);
    ASSERT(n == 9);
    for (int i = 1; i < n; i++) ASSERT(before[i - 1].dist <= before[i].dist);
    lib_reserve(&lib, S1, before[0].room_id, G(1, 10), G(1, 11), NULL);
    n = lib_nearest_free_rooms(&lib, from, G(1, 10), G(1, 11), 1, after, 9);
    ASSERT(n == 8 && after[0].room_id == before[1].room_id);
    n = lib_nearest_free_rooms(&lib, from, G(1, 10), G(1, 11), 10, after, 9);
    ASSERT(n == 1);                                       /* yalnız 10 kişilik oda */
    lib_free(&lib);
}

static void test_T18_bfs_vs_dijkstra(void)
{
    Library lib;
    setup(&lib);
    int from = graph_find_node(lib.g, "GIRIS"), to = lib_find_room(&lib, 1)->node;
    int hops[64], dist[64], pb[64], pd[64], path[64];
    bfs(lib.g, from, hops, pb);
    dijkstra_heap(lib.g, from, dist, pd);
    int bfs_len = graph_path(pb, to, path, 64);
    int dij_len = graph_path(pd, to, path, 64);
    ASSERT(bfs_len == hops[to] + 1);
    ASSERT(bfs_len < dij_len);                            /* BFS daha az kenarlı */
    ASSERT(hops[to] == 4 && dist[to] == 44);
    ASSERT(path[0] == from && path[dij_len - 1] == to);
    lib_free(&lib);
}

/* ================= CSV ================= */

static void test_csv_roundtrip(void)
{
    const char *path = "test_reservations.tmp.csv";
    Library a, b;
    setup(&a);
    int x, y, z;
    lib_reserve(&a, S1, 1, G(1, 10), G(1, 11), &x);
    lib_reserve(&a, S2, 1, G(1, 11), G(1, 13), &y);
    ASSERT(csv_save_reservations(&a, path));              /* dosya oluşur */
    lib_reserve(&a, S3, 2, G(1, 10), G(1, 11), &z);
    lib_cancel(&a, S3, z);
    ASSERT(csv_save_reservations(&a, path));              /* var olan dosyanın üzerine (Windows) */
    FILE *leftover = fopen("test_reservations.tmp.csv.tmp", "r");
    ASSERT(leftover == NULL);                             /* geçici dosya kalmamalı */
    if (leftover) fclose(leftover);

    setup(&b);
    ASSERT(csv_load_reservations(&b, path) == 0);
    ASSERT(b.nres == a.nres);
    for (int i = 0; i < a.nres && i < b.nres; i++)
        ASSERT(a.res[i].student_no == b.res[i].student_no && a.res[i].start == b.res[i].start &&
               a.res[i].end == b.res[i].end && a.res[i].status == b.res[i].status);
    Room *ra = lib_find_room(&a, 1), *rb = lib_find_room(&b, 1);
    ASSERT(it_size(ra->tree) == it_size(rb->tree) && it_is_valid(rb->tree));
    ASSERT(lib_reserve(&b, S4, 1, G(1, 10), G(1, 11), NULL) == ERR_CONFLICT);
    ASSERT(lib_advance_time(&b, G(1, 14), NULL) == 2);    /* heap de yeniden kuruldu */
    lib_free(&a);
    lib_free(&b);
    remove(path);
}

static void test_csv_bad_row(void)
{
    const char *path = "test_bad.tmp.csv";
    FILE *fp = fopen(path, "w");
    fprintf(fp, "id,student_no,room_id,start,end,status\n"
                "0,%d,1,2040,2100,ACTIVE\n"
                "1,99999999,2,2040,2100,ACTIVE\n"
                "2,%d,3,2040,2100,ACTIVE\n", S1, S2);
    fclose(fp);
    Library lib;
    setup(&lib);
    ASSERT(csv_load_reservations(&lib, path) == 2);      /* eksik yükleme bildirilir */
    ASSERT(lib.nres == 1);
    ASSERT(csv_load_reservations(&lib, "yok.csv") == -1);
    lib_free(&lib);
    remove(path);
}

int main(void)
{
    test_heap();
    test_queue_stack();
    test_avl_random();
    test_avl_sorted_height();
    test_sort();
    test_search();
    test_graph_lab();
    test_graph_random();
    test_T1_T2_T3_T8();
    test_T4_T5_T6_T7_T10();
    test_check_slot();
    test_T9_checkin();
    test_T11_T12_waitlist();
    test_waitlist_own_slot();
    test_busy_elsewhere();
    test_T13_noshow();
    test_T14_ban();
    test_T14_old_noshows_expire();
    test_T15_undo_redo();
    test_T16_undo_rejected();
    test_T17_nearest();
    test_T18_bfs_vs_dijkstra();
    test_csv_roundtrip();
    test_csv_bad_row();
    printf("Geçen: %d, kalan: %d\n", passed, failed);
    return failed ? 1 : 0;
}
