/* main.c - CLI menüsü ve --demo modu */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "csv.h"
#include "sort.h"

#define DATA_DIR "data"
#define RES_PATH "data/reservations.csv"
#define MAX_NODES 128

/* ================= Yazdırma ================= */

/* dakika -> "G1 14:00"; dönen metin 4 çağrıda bir üzerine yazılır */
static const char *fmt_time(int t)
{
    static char buf[4][32];
    static int k = 0;
    k = (k + 1) % 4;
    snprintf(buf[k], sizeof buf[k], "G%d %02d:%02d", t / DAY_MIN, (t % DAY_MIN) / 60, t % 60);
    return buf[k];
}

static void print_reservation(Library *lib, const Reservation *r)
{
    /* Ad en sonda: printf genişliği bayt saydığı için Türkçe harfler sütunu kaydırır */
    printf("  #%-3d %-9s %s - %02d:00  %-10s %s\n", r->id,
           lib_find_room(lib, r->room_id)->name, fmt_time(r->start),
           (r->end % DAY_MIN) / 60, lib_status_name(r->status),
           lib_find_student(lib, r->student_no)->name);
}

typedef struct { Library *lib; int day; int printed; } Occupancy;

static void print_busy(const ITNode *n, void *ctx)
{
    Occupancy *o = ctx;
    if (n->start / DAY_MIN != o->day) return;
    printf(" [%02d-%02d]", (n->start % DAY_MIN) / 60, (n->end % DAY_MIN) / 60);
    o->printed++;
}

static void list_rooms(Library *lib)
{
    Occupancy o = { lib, lib->now / DAY_MIN, 0 };
    printf("Bugünkü (G%d) doluluk:\n", o.day);
    for (int i = 0; i < lib->nrooms; i++) {
        const Room *r = &lib->rooms[i];
        printf("  %d) %-9s kapasite %-2d :", r->id, r->name, r->capacity);
        o.printed = 0;
        it_inorder(r->tree, print_busy, &o);       /* inorder: başlangıç sırasıyla */
        printf(o.printed ? "\n" : " boş\n");
    }
}

static void print_path(const Library *lib, const int *prev, int dst)
{
    int path[MAX_NODES];
    int len = graph_path(prev, dst, path, MAX_NODES);
    for (int i = 0; i < len; i++)
        printf("%s%s", i ? " -> " : "  ", lib->g->names[path[i]]);
    printf("\n");
}

static void show_bfs_and_dijkstra(Library *lib, int from, int to)
{
    int hops[MAX_NODES], dist[MAX_NODES], prev[MAX_NODES];

    bfs(lib->g, from, hops, prev);
    if (hops[to] < 0) {
        printf("Yol yok.\n");
        return;
    }
    printf("BFS (en az geçiş): %d geçiş\n", hops[to]);
    print_path(lib, prev, to);

    dijkstra_heap(lib->g, from, dist, prev);
    printf("Dijkstra (en kısa yürüme): %d metre\n", dist[to]);
    print_path(lib, prev, to);
}

static void suggest_rooms(Library *lib, int from, int start, int end, int min_cap)
{
    RoomOption opt[3];
    int n = lib_nearest_free_rooms(lib, from, start, end, min_cap, opt, 3);
    if (n == 0) {
        printf("Bu saatte uygun boş oda yok.\n");
        return;
    }
    printf("%s'ten en yakın boş odalar:\n", lib->g->names[from]);
    for (int i = 0; i < n; i++)
        printf("  %d. %-9s (oda no %d) %d m\n", i + 1,
               lib_find_room(lib, opt[i].room_id)->name, opt[i].room_id, opt[i].dist);
}

/* ================= Sıralı listeleme ================= */

static int cmp_res_time(const void *a, const void *b)
{
    const Reservation *x = a, *y = b;
    if (x->start != y->start) return x->start < y->start ? -1 : 1;
    return (x->id > y->id) - (x->id < y->id);
}

static int cmp_res_room(const void *a, const void *b)
{
    const Reservation *x = a, *y = b;
    if (x->room_id != y->room_id) return x->room_id < y->room_id ? -1 : 1;
    return cmp_res_time(a, b);
}

static int cmp_res_student(const void *a, const void *b)
{
    const Reservation *x = a, *y = b;
    if (x->student_no != y->student_no) return x->student_no < y->student_no ? -1 : 1;
    return cmp_res_time(a, b);
}

/* key: 1 zaman, 2 oda, 3 öğrenci; alg: 1 merge, 2 quick, 3 heap */
static void list_sorted(Library *lib, int key, int alg)
{
    static const cmp_fn cmps[] = { cmp_res_time, cmp_res_room, cmp_res_student };
    void (*const sorts[])(void **, int, cmp_fn) = { merge_sort, quick_sort, heap_sort };
    static const char *const names[] = { "merge sort", "quick sort", "heap sort" };

    if (lib->nres == 0) {
        printf("Rezervasyon yok.\n");
        return;
    }
    Reservation **p = malloc((size_t)lib->nres * sizeof *p);
    if (!p) abort();
    for (int i = 0; i < lib->nres; i++) p[i] = &lib->res[i];
    sorts[alg - 1]((void **)p, lib->nres, cmps[key - 1]);
    printf("%s ile sıralı liste:\n", names[alg - 1]);
    for (int i = 0; i < lib->nres; i++) print_reservation(lib, p[i]);
    free(p);
}

static void walk_library(Library *lib)
{
    int order[MAX_NODES];
    int start = graph_find_node(lib->g, "GIRIS");
    if (start < 0) start = 0;
    int n = dfs(lib->g, start, order);
    printf("DFS gezme sırası:\n ");
    for (int i = 0; i < n; i++) printf(" %s%s", lib->g->names[order[i]], i + 1 < n ? "," : "\n");

    int reachable = 0;
    for (int r = 0; r < lib->nrooms; r++)
        for (int i = 0; i < n; i++)
            if (order[i] == lib->rooms[r].node) {
                reachable++;
                break;
            }
    printf("Girişten ulaşılabilen oda: %d / %d\n", reachable, lib->nrooms);
}

/* ================= Girdi okuma ================= */

/* Bir satır okur; dosya sonunda (Ctrl+D) programdan çıkar */
static void read_line(const char *prompt, char *buf, int size)
{
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, size, stdin)) {
        printf("\n");
        exit(0);
    }
    if (!strchr(buf, '\n')) {                      /* uzun satırın kalanını at */
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}

/* Geçerli bir sayı girilene kadar sorar */
static int read_int(const char *prompt)
{
    char line[64], *end;
    for (;;) {
        read_line(prompt, line, sizeof line);
        long v = strtol(line, &end, 10);
        if (end != line && *end == '\0' && v >= -1000000000L && v <= 1000000000L)
            return (int)v;
        printf("Lütfen bir sayı girin.\n");
    }
}

/* "gün saat" biçimi: 1 14 = yarın 14.00 */
static int read_time(const char *prompt)
{
    char line[64], extra;
    int day, hour;
    for (;;) {
        read_line(prompt, line, sizeof line);
        if (sscanf(line, "%9d %9d %c", &day, &hour, &extra) == 2 &&
            day >= 0 && day <= 100000 && hour >= 0 && hour <= 23)
            return day * DAY_MIN + hour * 60;
        printf("Biçim: gün saat (ör. 1 14)\n");
    }
}

/* Başlangıç ve süre sorar */
static void read_slot(int *start, int *end)
{
    *start = read_time("Başlangıç (gün saat): ");
    int hours = read_int("Süre (saat): ");
    if (hours < 0 || hours > 24) hours = 0;        /* kural kontrolü reddeder */
    *end = *start + hours * 60;
}

/* Düğüm adını ya da oda numarasını düğüm indisine çevirir */
static int read_node(Library *lib, const char *prompt)
{
    char line[64], *end;
    for (;;) {
        read_line(prompt, line, sizeof line);
        int node = graph_find_node(lib->g, line);
        if (node >= 0) return node;
        long id = strtol(line, &end, 10);
        if (end != line && *end == '\0' && id >= 0 && id <= 1000000000L) {
            Room *r = lib_find_room(lib, (int)id);
            if (r) return r->node;
        }
        printf("Bilinmeyen yer. Örnek: GIRIS, KORIDOR_1 ya da oda numarası (1-%d).\n", lib->nrooms);
    }
}

static void print_result(Err e)
{
    printf("%s%s\n", e == OK ? "" : "HATA: ", lib_strerror(e));
}

/* ================= Menü ================= */

static void print_menu(const Library *lib)
{
    printf("\n=== ReservLib-DS  (saat: %s) ===\n", fmt_time(lib->now));
    printf(" 1) Odaları ve bugünkü doluluğu listele    8) En az geçişli yol (BFS)\n"
           " 2) Rezervasyon yap                        9) Rezervasyonları sırala (merge / quick / heap)\n"
           " 3) Rezervasyon iptal et                  10) Öğrenci ara (binary search)\n"
           " 4) Check-in yap                          11) Geri al     12) Yinele\n"
           " 5) Bekleme listesine gir                 13) Kütüphaneyi dolaş (DFS)\n"
           " 6) Saati ilerlet (gelmeme kontrolü)      14) Kaydet (CSV)\n"
           " 7) En yakın boş odayı öner (Dijkstra)     0) Çıkış\n");
}

static void run_menu(Library *lib, int can_save)
{
    for (;;) {
        print_menu(lib);
        int choice = read_int("Seçim: ");
        switch (choice) {
        case 0:
            return;
        case 1:
            list_rooms(lib);
            break;
        case 2: {
            int no = read_int("Öğrenci no: "), room = read_int("Oda no: ");
            int start, end, id;
            read_slot(&start, &end);
            Err e = lib_reserve(lib, no, room, start, end, &id);
            print_result(e);
            if (e == OK) print_reservation(lib, &lib->res[id]);
            if (e == ERR_CONFLICT) {
                printf("Çakışma çözüm önerisi:\n");
                suggest_rooms(lib, lib_find_room(lib, room)->node, start, end, 1);
            }
            break;
        }
        case 3: {
            int no = read_int("Öğrenci no: "), id = read_int("Rezervasyon no (#): ");
            print_result(lib_cancel(lib, no, id));
            break;
        }
        case 4: {
            int no = read_int("Öğrenci no: "), id = read_int("Rezervasyon no (#): ");
            char code[32];
            read_line("Kapıdaki oda kodu: ", code, sizeof code);
            print_result(lib_checkin(lib, no, id, code));
            break;
        }
        case 5: {
            int no = read_int("Öğrenci no: "), room = read_int("Oda no: ");
            int start, end;
            read_slot(&start, &end);
            print_result(lib_join_waitlist(lib, no, room, start, end));
            break;
        }
        case 6: {
            char line[64], extra;
            int day, hour, minute = 0;
            read_line("Yeni saat (gün saat [dakika]): ", line, sizeof line);
            int n = sscanf(line, "%9d %9d %9d %c", &day, &hour, &minute, &extra);
            if (n < 2 || n > 3 || day < 0 || day > 100000 || hour < 0 || hour > 23 ||
                minute < 0 || minute > 59) {
                printf("Biçim: gün saat [dakika] (ör. 1 10 16)\n");
                break;
            }
            int assigned;
            int noshow = lib_advance_time(lib, day * DAY_MIN + hour * 60 + minute, &assigned);
            if (noshow < 0) printf("HATA: Saat geriye alınamaz.\n");
            else printf("Gelinmedi: %d, bekleme listesinden atanan: %d\n", noshow, assigned);
            break;
        }
        case 7: {
            int from = read_node(lib, "Neredesiniz (düğüm adı / oda no): ");
            int start, end;
            read_slot(&start, &end);
            Err e = lib_check_slot(start, end);      /* süre ve açık saatler */
            if (e == OK && start < lib->now) e = ERR_PAST;
            if (e != OK)
                print_result(e);
            else
                suggest_rooms(lib, from, start, end, read_int("En az kaç kişilik: "));
            break;
        }
        case 8: {
            int from = read_node(lib, "Nereden (düğüm adı / oda no): ");
            int to = read_node(lib, "Nereye (düğüm adı / oda no): ");
            show_bfs_and_dijkstra(lib, from, to);
            break;
        }
        case 9: {
            int key = read_int("Anahtar (1 zaman, 2 oda, 3 öğrenci): ");
            int alg = read_int("Algoritma (1 merge, 2 quick, 3 heap): ");
            if (key < 1 || key > 3 || alg < 1 || alg > 3) printf("Geçersiz seçim.\n");
            else list_sorted(lib, key, alg);
            break;
        }
        case 10: {
            Student *s = lib_find_student(lib, read_int("Öğrenci no: "));
            if (!s) {
                print_result(ERR_NO_STUDENT);
                break;
            }
            printf("%d %s | gelmeme: %d", s->no, s->name, s->noshow_count);
            if (s->banned_until > lib->now) printf(" | yasak bitişi: %s", fmt_time(s->banned_until));
            printf("\n");
            for (int i = 0; i < s->res_count; i++) print_reservation(lib, &lib->res[s->res_ids[i]]);
            break;
        }
        case 11:
            print_result(lib_undo(lib));
            break;
        case 12:
            print_result(lib_redo(lib));
            break;
        case 13:
            walk_library(lib);
            break;
        case 14:
            if (!can_save)
                printf("HATA: %s eksik yüklendi; veri kaybolmasın diye üzerine yazılmıyor.\n"
                       "Dosyadaki hatalı satırı düzeltip programı yeniden açın.\n", RES_PATH);
            else
                printf(csv_save_reservations(lib, RES_PATH) ? "Kaydedildi.\n" : "HATA: Kaydedilemedi.\n");
            break;
        default:
            printf("Geçersiz seçim.\n");
        }
    }
}

/* ================= Demo ================= */

static int demo_reserve(Library *lib, int no, int room, int start, int end)
{
    int id = -1;
    Err e = lib_reserve(lib, no, room, start, end, &id);
    printf("> %s, %s, %s-%02d:00 rezervasyonu: %s\n", lib_find_student(lib, no)->name,
           lib_find_room(lib, room)->name, fmt_time(start), (end % DAY_MIN) / 60, lib_strerror(e));
    return id;
}

/* Kullanıcı girişi beklemeyen senaryo. Dosyaya hiçbir şey kaydetmez. */
static void run_demo(Library *lib)
{
    const int G1 = DAY_MIN, ayse = 22010001, mehmet = 22010002, zeynep = 22010003,
              ali = 22010004, elif = 22010005;
    int entrance = graph_find_node(lib->g, "GIRIS");

    printf("=== ReservLib-DS demo (saat: %s) ===\n", fmt_time(lib->now));

    printf("\n--- 1. Rezervasyonlar (aralık ağacı) ---\n");
    int r_ayse = demo_reserve(lib, ayse, 1, G1 + 600, G1 + 720);
    int r_mehmet = demo_reserve(lib, mehmet, 2, G1 + 600, G1 + 720);
    demo_reserve(lib, zeynep, 3, G1 + 600, G1 + 660);
    demo_reserve(lib, zeynep, 3, G1 + 660, G1 + 720);
    demo_reserve(lib, zeynep, 3, G1 + 720, G1 + 780);

    printf("\n--- 2. Çakışan istek ve çözüm önerisi (Dijkstra) ---\n");
    demo_reserve(lib, ali, 1, G1 + 660, G1 + 720);
    suggest_rooms(lib, entrance, G1 + 660, G1 + 720, 1);

    printf("\n--- 3. Bekleme listesi (kuyruk) ---\n");
    printf("> Ali, Oda 101 G1 10:00-12:00 için sıraya giriyor: %s\n",
           lib_strerror(lib_join_waitlist(lib, ali, 1, G1 + 600, G1 + 720)));

    printf("\n--- 4. İptal: bekleyene otomatik atama ---\n");
    printf("> Ayşe iptal ediyor: %s\n", lib_strerror(lib_cancel(lib, ayse, r_ayse)));
    int r_ali = lib->nres - 1;
    print_reservation(lib, &lib->res[r_ali]);

    printf("\n--- 5. Geri al / yinele (iki yığın) ---\n");
    printf("> Ayşe'nin iptali geri alınmak isteniyor: %s\n", lib_strerror(lib_undo(lib)));
    int r_elif = demo_reserve(lib, elif, 4, G1 + 840, G1 + 900);
    printf("> Geri al: %s\n", lib_strerror(lib_undo(lib)));
    print_reservation(lib, &lib->res[r_elif]);
    printf("> Yinele: %s\n", lib_strerror(lib_redo(lib)));
    print_reservation(lib, &lib->res[r_elif]);

    printf("\n--- 6. Check-in ---\n");
    lib_advance_time(lib, G1 + 605, NULL);
    printf("> Saat %s. Mehmet doğru kodla check-in: %s\n", fmt_time(lib->now),
           lib_strerror(lib_checkin(lib, mehmet, r_mehmet, lib_find_room(lib, 2)->code)));

    printf("\n--- 7. Gelmeme ve ceza (min-heap) ---\n");
    int noshow = lib_advance_time(lib, G1 + 736, NULL);
    printf("> Saat %s: %d rezervasyon 'Gelinmedi' oldu.\n", fmt_time(lib->now), noshow);
    Student *z = lib_find_student(lib, zeynep);
    printf("> %s: %d gelmeme, yasak bitişi %s\n", z->name, z->noshow_count, fmt_time(z->banned_until));
    demo_reserve(lib, zeynep, 5, 2 * DAY_MIN + 600, 2 * DAY_MIN + 660);

    printf("\n--- 8. Sıralı listeleme ---\n");
    list_sorted(lib, 1, 1);
    list_sorted(lib, 2, 2);
    list_sorted(lib, 3, 3);

    printf("\n--- 9. Yol bulma: GIRIS -> Oda 101 ---\n");
    show_bfs_and_dijkstra(lib, entrance, lib_find_room(lib, 1)->node);

    printf("\n--- 10. Kütüphaneyi dolaşma (DFS) ---\n");
    walk_library(lib);
}

int main(int argc, char **argv)
{
    int demo = argc > 1 && strcmp(argv[1], "--demo") == 0;
    if (argc > 1 && !demo) {
        fprintf(stderr, "Kullanım: %s [--demo]\n", argv[0]);
        return 1;
    }
    Library lib;
    if (!lib_init(&lib)) return 1;
    if (!csv_load_static(&lib, DATA_DIR) || lib.g->n > MAX_NODES) {
        fprintf(stderr, "Veri yüklenemedi. Programı proje klasöründen çalıştırın.\n");
        lib_free(&lib);
        return 1;
    }
    if (demo) {
        run_demo(&lib);              /* her zaman boş rezervasyonla başlar */
    } else {
        int rejected = csv_load_reservations(&lib, RES_PATH);
        run_menu(&lib, rejected <= 0);
    }
    lib_free(&lib);
    return 0;
}
