#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reservlib.h"
#include "sort.h"

/* Diziyi gerekirse 2 kat büyütür; bellek yoksa 0 */
static int grow(void **arr, int count, int *cap, size_t size)
{
    if (count < *cap) return 1;
    int ncap = *cap ? *cap * 2 : 16;
    void *p = realloc(*arr, (size_t)ncap * size);
    if (!p) return 0;
    *arr = p;
    *cap = ncap;
    return 1;
}

/* ================= Kurulum ================= */

int lib_init(Library *lib)
{
    memset(lib, 0, sizeof *lib);
    lib->g = graph_create();
    if (!lib->g) return 0;
    heap_init(&lib->upcoming);
    stack_init(&lib->undo);
    stack_init(&lib->redo);
    lib->now = OPEN_MIN;
    return 1;
}

void lib_free(Library *lib)
{
    for (int i = 0; i < lib->nrooms; i++) {
        it_free(lib->rooms[i].tree);
        queue_free(&lib->rooms[i].waitlist);
    }
    for (int i = 0; i < lib->nstudents; i++) free(lib->students[i].res_ids);
    free(lib->rooms);
    free(lib->students);
    free(lib->by_no);
    free(lib->res);
    free(lib->wait);
    graph_free(lib->g);
    heap_free(&lib->upcoming);
    stack_free(&lib->undo);
    stack_free(&lib->redo);
    memset(lib, 0, sizeof *lib);
}

int lib_add_room(Library *lib, int id, const char *name, int capacity, int node, const char *code)
{
    if (lib_find_room(lib, id)) return 0;
    if (!grow((void **)&lib->rooms, lib->nrooms, &lib->room_cap, sizeof *lib->rooms)) return 0;
    Room *r = &lib->rooms[lib->nrooms++];
    memset(r, 0, sizeof *r);
    r->id = id;
    r->capacity = capacity;
    r->node = node;
    snprintf(r->name, NAME_LEN, "%s", name);
    snprintf(r->code, CODE_LEN, "%s", code);
    queue_init(&r->waitlist);
    return 1;
}

int lib_add_student(Library *lib, int no, const char *name)
{
    if (!grow((void **)&lib->students, lib->nstudents, &lib->student_cap, sizeof *lib->students))
        return 0;
    Student *s = &lib->students[lib->nstudents++];
    memset(s, 0, sizeof *s);
    s->no = no;
    snprintf(s->name, NAME_LEN, "%s", name);
    free(lib->by_no);                  /* dizin eskidi, yeniden kurulacak */
    lib->by_no = NULL;
    return 1;
}

static int cmp_student_no(const void *a, const void *b)
{
    int x = ((const Student *)a)->no, y = ((const Student *)b)->no;
    return (x > y) - (x < y);
}

void lib_index_students(Library *lib)
{
    free(lib->by_no);
    lib->by_no = malloc((size_t)(lib->nstudents ? lib->nstudents : 1) * sizeof *lib->by_no);
    if (!lib->by_no) abort();
    for (int i = 0; i < lib->nstudents; i++) lib->by_no[i] = &lib->students[i];
    merge_sort((void **)lib->by_no, lib->nstudents, cmp_student_no);
}

Student *lib_find_student(Library *lib, int no)
{
    if (!lib->by_no) lib_index_students(lib);
    Student key;
    key.no = no;
    int i = binary_search((void *const *)lib->by_no, lib->nstudents, &key, cmp_student_no);
    return i < 0 ? NULL : lib->by_no[i];
}

Room *lib_find_room(Library *lib, int id)
{
    for (int i = 0; i < lib->nrooms; i++)
        if (lib->rooms[i].id == id) return &lib->rooms[i];
    return NULL;
}

/* ================= Yardımcılar ================= */

/* Rezervasyonu odanın ağacına ve gelmeme heap'ine koyar */
static void activate(Library *lib, int res_id)
{
    Reservation *r = &lib->res[res_id];
    Room *room = lib_find_room(lib, r->room_id);
    r->status = RES_ACTIVE;
    room->tree = it_insert(room->tree, r->start, r->end, r->id);
    if (!heap_push(&lib->upcoming, r->start, r->id)) abort();
}

/* Ağaçtan siler ve yeni durumu yazar. Heap'teki kayıt kalır (tembel silme). */
static void deactivate(Library *lib, int res_id, ResStatus status)
{
    Reservation *r = &lib->res[res_id];
    Room *room = lib_find_room(lib, r->room_id);
    room->tree = it_delete(room->tree, r->start, r->id);
    r->status = status;
}

/* Yeni kayıt açar (kurallar önceden kontrol edilmiş olmalı); id döndürür, yoksa -1 */
static int new_reservation(Library *lib, Student *s, int room_id, int start, int end)
{
    if (!grow((void **)&lib->res, lib->nres, &lib->res_cap, sizeof *lib->res)) return -1;
    if (!grow((void **)&s->res_ids, s->res_count, &s->res_cap, sizeof *s->res_ids)) return -1;
    int id = lib->nres++;
    Reservation r = { id, s->no, room_id, start, end, RES_ACTIVE };
    lib->res[id] = r;
    s->res_ids[s->res_count++] = id;
    return id;
}

int lib_restore_reservation(Library *lib, int id, int student_no, int room_id,
                            int start, int end, ResStatus status)
{
    Student *s = lib_find_student(lib, student_no);
    Room *room = lib_find_room(lib, room_id);
    if (!s || !room || id != lib->nres || start < 0 || start >= end) return 0;
    int active = status == RES_ACTIVE || status == RES_CHECKED_IN;
    if (active && it_find_overlap(room->tree, start, end) != -1) return 0;
    if (new_reservation(lib, s, room_id, start, end) < 0) return 0;
    lib->res[id].status = status;
    if (status == RES_ACTIVE)
        activate(lib, id);
    else if (status == RES_CHECKED_IN)
        room->tree = it_insert(room->tree, start, end, id);
    return 1;
}

/* Öğrencinin verilen gündeki aktif rezervasyonlarının toplam süresi */
static int daily_total(const Library *lib, const Student *s, int day)
{
    int total = 0;
    for (int i = 0; i < s->res_count; i++) {
        const Reservation *r = &lib->res[s->res_ids[i]];
        if ((r->status == RES_ACTIVE || r->status == RES_CHECKED_IN) && r->start / DAY_MIN == day)
            total += r->end - r->start;
    }
    return total;
}

/* Öğrencinin [start, end) ile çakışan, başka bir odadaki aktif rezervasyonu var mı.
 * Aynı odadaki çakışma oda dolu sayılır (ERR_CONFLICT), burada bakılmaz. */
static int busy_elsewhere(const Library *lib, const Student *s, int room_id, int start, int end)
{
    for (int i = 0; i < s->res_count; i++) {
        const Reservation *r = &lib->res[s->res_ids[i]];
        if ((r->status == RES_ACTIVE || r->status == RES_CHECKED_IN) && r->room_id != room_id &&
            r->start < end && start < r->end)
            return 1;
    }
    return 0;
}

/* ================= Kurallar ve işlemler ================= */

Err lib_check_slot(int start, int end)
{
    if (start < 0 || end <= start) return ERR_DURATION;
    int duration = end - start;
    if (duration < MIN_DURATION || duration > MAX_DURATION || duration % 60 != 0)
        return ERR_DURATION;

    int clock = start % DAY_MIN;                    /* gün içindeki saat */
    if (clock % 60 != 0 || clock < OPEN_MIN || clock + duration > CLOSE_MIN)
        return ERR_HOURS;
    return OK;
}

Err lib_check_rules(Library *lib, int student_no, int room_id, int start, int end)
{
    Student *s = lib_find_student(lib, student_no);
    if (!s) return ERR_NO_STUDENT;
    Room *room = lib_find_room(lib, room_id);
    if (!room) return ERR_NO_ROOM;

    Err e = lib_check_slot(start, end);
    if (e != OK) return e;
    int duration = end - start;
    if (start < lib->now) return ERR_PAST;
    if (start / DAY_MIN - lib->now / DAY_MIN > MAX_DAYS_AHEAD) return ERR_TOO_FAR;
    if (s->banned_until > lib->now) return ERR_BANNED;
    if (daily_total(lib, s, start / DAY_MIN) + duration > DAILY_LIMIT)
        return ERR_DAILY_LIMIT;
    if (busy_elsewhere(lib, s, room_id, start, end)) return ERR_BUSY;
    if (it_find_overlap(room->tree, start, end) != -1) return ERR_CONFLICT;
    return OK;
}

Err lib_reserve(Library *lib, int student_no, int room_id, int start, int end, int *out_id)
{
    Err e = lib_check_rules(lib, student_no, room_id, start, end);
    if (e != OK) return e;

    int id = new_reservation(lib, lib_find_student(lib, student_no), room_id, start, end);
    if (id < 0) abort();
    activate(lib, id);

    Action a = { ACT_RESERVE, id };
    if (!push(&lib->undo, a)) abort();
    stack_reset(&lib->redo);                        /* yeni işlem: yineleme geçmişi silinir */
    if (out_id) *out_id = id;
    return OK;
}

/* Odada yer açılınca bekleme kuyruğunu FIFO sırasıyla dener.
 * Kuyruktaki her kayıt bir kez çıkarılır: kurallara uyan rezervasyon alır,
 * uymayan ve başlangıcı geçmemiş olan sıranın sonuna geri döner (sıra korunur).
 * Atanan rezervasyon sayısını döndürür. */
static int process_waitlist(Library *lib, int room_id)
{
    Room *room = lib_find_room(lib, room_id);
    int pending = room->waitlist.cnt, assigned = 0;

    while (pending-- > 0) {
        int idx;
        dequeue(&room->waitlist, &idx);
        WaitEntry *w = &lib->wait[idx];
        if (lib_check_rules(lib, w->student_no, w->room_id, w->start, w->end) == OK) {
            int id = new_reservation(lib, lib_find_student(lib, w->student_no),
                                     w->room_id, w->start, w->end);
            if (id < 0) abort();
            activate(lib, id);
            w->active = 0;
            assigned++;
        } else if (w->start >= lib->now) {
            if (!enqueue(&room->waitlist, idx)) abort();
        } else {
            w->active = 0;                          /* zamanı geçti, listeden düşer */
        }
    }
    return assigned;
}

/* İptalin ortak kısmı (lib_cancel ve yinele kullanır) */
static Err cancel_core(Library *lib, int res_id)
{
    Reservation *r = &lib->res[res_id];
    if (r->status != RES_ACTIVE) return ERR_STATE;
    if (lib->now >= r->start) return ERR_STARTED;
    int room_id = r->room_id;
    deactivate(lib, res_id, RES_CANCELLED);
    process_waitlist(lib, room_id);                 /* dikkat: res dizisi taşınabilir */
    return OK;
}

Err lib_cancel(Library *lib, int student_no, int res_id)
{
    if (res_id < 0 || res_id >= lib->nres) return ERR_NOT_FOUND;
    if (lib->res[res_id].student_no != student_no) return ERR_NOT_OWNER;

    Err e = cancel_core(lib, res_id);
    if (e != OK) return e;

    Action a = { ACT_CANCEL, res_id };
    if (!push(&lib->undo, a)) abort();
    stack_reset(&lib->redo);
    return OK;
}

Err lib_checkin(Library *lib, int student_no, int res_id, const char *code)
{
    if (res_id < 0 || res_id >= lib->nres) return ERR_NOT_FOUND;
    Reservation *r = &lib->res[res_id];
    if (r->student_no != student_no) return ERR_NOT_OWNER;
    if (r->status == RES_CANCELLED || r->status == RES_CHECKED_IN) return ERR_STATE;
    if (lib->now < r->start || lib->now > r->start + CHECKIN_WINDOW) return ERR_CHECKIN_WINDOW;
    if (r->status != RES_ACTIVE) return ERR_STATE;
    if (strcmp(lib_find_room(lib, r->room_id)->code, code) != 0) return ERR_BAD_CODE;
    r->status = RES_CHECKED_IN;                     /* ağaçta kalır: oda dolu */
    return OK;
}

Err lib_join_waitlist(Library *lib, int student_no, int room_id, int start, int end)
{
    Err e = lib_check_rules(lib, student_no, room_id, start, end);
    if (e == OK) return ERR_NOT_FULL;               /* oda boş, doğrudan rezervasyon yapılmalı */
    if (e != ERR_CONFLICT) return e;

    /* Dilim zaten öğrencinin kendisindeyse sıraya giremez */
    const Student *s = lib_find_student(lib, student_no);
    for (int i = 0; i < s->res_count; i++) {
        const Reservation *r = &lib->res[s->res_ids[i]];
        if ((r->status == RES_ACTIVE || r->status == RES_CHECKED_IN) && r->room_id == room_id &&
            r->start < end && start < r->end)
            return ERR_STATE;
    }

    for (int i = 0; i < lib->nwait; i++) {          /* aynı istek iki kez giremez */
        const WaitEntry *w = &lib->wait[i];
        if (w->active && w->student_no == student_no && w->room_id == room_id &&
            w->start == start && w->end == end)
            return ERR_STATE;
    }
    if (!grow((void **)&lib->wait, lib->nwait, &lib->wait_cap, sizeof *lib->wait)) abort();
    WaitEntry w = { student_no, room_id, start, end, 1 };
    lib->wait[lib->nwait] = w;
    if (!enqueue(&lib_find_room(lib, room_id)->waitlist, lib->nwait)) abort();
    lib->nwait++;
    return OK;
}

/* Gelmeme kaydı: son NOSHOW_WINDOW içinde NOSHOW_LIMIT gelmeme -> yasak */
static void record_noshow(Library *lib, Student *s, int when)
{
    s->noshow_times[s->noshow_count % NOSHOW_LIMIT] = when;
    s->noshow_count++;
    if (s->noshow_count >= NOSHOW_LIMIT) {
        /* dairesel dizide sıradaki yazılacak yer, son 3 kaydın en eskisidir */
        int oldest = s->noshow_times[s->noshow_count % NOSHOW_LIMIT];
        if (when - oldest <= NOSHOW_WINDOW)
            s->banned_until = lib->now + BAN_DURATION;
    }
}

int lib_advance_time(Library *lib, int new_now, int *assigned_from_waitlist)
{
    if (assigned_from_waitlist) *assigned_from_waitlist = 0;
    if (new_now < lib->now) return -1;
    lib->now = new_now;

    int noshows = 0;
    HeapItem top;
    while (heap_peek(&lib->upcoming, &top) && top.key + CHECKIN_WINDOW < lib->now) {
        heap_pop(&lib->upcoming, NULL);
        Reservation *r = &lib->res[top.val];
        if (r->status != RES_ACTIVE) continue;      /* tembel silme: eski kayıt */
        int room_id = r->room_id, start = r->start;
        Student *s = lib_find_student(lib, r->student_no);
        deactivate(lib, top.val, RES_NO_SHOW);
        record_noshow(lib, s, start);
        noshows++;
        int assigned = process_waitlist(lib, room_id);
        if (assigned_from_waitlist) *assigned_from_waitlist += assigned;
    }
    return noshows;
}

/* İptal edilmiş bir rezervasyonu, kurallar hâlâ izin veriyorsa geri getirir */
static Err reactivate(Library *lib, int res_id)
{
    Reservation *r = &lib->res[res_id];
    if (r->status != RES_CANCELLED) return ERR_STATE;
    Err e = lib_check_rules(lib, r->student_no, r->room_id, r->start, r->end);
    if (e != OK) return e;
    activate(lib, res_id);
    return OK;
}

/* Reddedilen işlem yığından atılır; yoksa altındaki işlemlere hiç sıra gelmez */
Err lib_undo(Library *lib)
{
    Action a;
    if (!pop(&lib->undo, &a)) return ERR_NOTHING;
    Err e = a.type == ACT_RESERVE ? cancel_core(lib, a.res_id) : reactivate(lib, a.res_id);
    if (e == OK && !push(&lib->redo, a)) abort();
    return e;
}

Err lib_redo(Library *lib)
{
    Action a;
    if (!pop(&lib->redo, &a)) return ERR_NOTHING;
    Err e = a.type == ACT_RESERVE ? reactivate(lib, a.res_id) : cancel_core(lib, a.res_id);
    if (e == OK && !push(&lib->undo, a)) abort();
    return e;
}

/* ================= En yakın boş oda ================= */

static int cmp_option(const void *a, const void *b)
{
    int x = ((const RoomOption *)a)->dist, y = ((const RoomOption *)b)->dist;
    return (x > y) - (x < y);
}

int lib_nearest_free_rooms(Library *lib, int from_node, int start, int end, int min_cap,
                           RoomOption *out, int max_out)
{
    if (from_node < 0 || from_node >= lib->g->n || lib->nrooms == 0) return 0;
    int *dist = malloc((size_t)lib->g->n * sizeof *dist);
    int *prev = malloc((size_t)lib->g->n * sizeof *prev);
    RoomOption *opt = malloc((size_t)lib->nrooms * sizeof *opt);
    RoomOption **ptr = malloc((size_t)lib->nrooms * sizeof *ptr);
    if (!dist || !prev || !opt || !ptr) abort();

    dijkstra_heap(lib->g, from_node, dist, prev);   /* tek seferde tüm odaların mesafesi */

    int n = 0;
    for (int i = 0; i < lib->nrooms; i++) {
        const Room *r = &lib->rooms[i];
        if (r->capacity < min_cap || dist[r->node] == GRAPH_INF) continue;
        if (it_find_overlap(r->tree, start, end) != -1) continue;
        opt[n].room_id = r->id;
        opt[n].dist = dist[r->node];
        ptr[n] = &opt[n];
        n++;
    }
    merge_sort((void **)ptr, n, cmp_option);        /* kararlı: eşit mesafede oda sırası */
    if (n > max_out) n = max_out;
    for (int i = 0; i < n; i++) out[i] = *ptr[i];

    free(dist);
    free(prev);
    free(opt);
    free(ptr);
    return n;
}

/* ================= Metinler ================= */

const char *lib_strerror(Err e)
{
    static const char *const msg[] = {
        "Tamam", "Öğrenci bulunamadı", "Oda bulunamadı", "Süre 1, 2 ya da 3 saat olmalı",
        "Saat 08.00-22.00 arasında ve tam saat olmalı", "Geçmiş bir saat seçilemez",
        "En fazla 7 gün sonrası seçilebilir", "Günlük 3 saat sınırı aşılıyor",
        "Gelmeme cezası nedeniyle yasaklısınız", "Oda bu saatte dolu",
        "Rezervasyon bulunamadı", "Bu rezervasyon size ait değil",
        "Rezervasyon başladı, iptal edilemez", "Check-in süresi dışında",
        "Oda kodu yanlış", "İşlem rezervasyonun şu anki durumuna uygun değil",
        "Oda boş; bekleme listesi yerine rezervasyon yapın", "Geri alınacak/yinelenecek işlem yok",
        "Bu saatte başka bir odada rezervasyonunuz var"
    };
    return (e >= OK && e <= ERR_BUSY) ? msg[e] : "Bilinmeyen hata";
}

const char *lib_status_name(ResStatus s)
{
    static const char *const name[] = { "ACTIVE", "CHECKED_IN", "CANCELLED", "NO_SHOW" };
    return (s >= RES_ACTIVE && s <= RES_NO_SHOW) ? name[s] : "?";
}
