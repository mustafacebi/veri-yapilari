/* reservlib.h - İş kuralları: rezervasyon, bekleme listesi, gelmeme cezası,
 * geri al / yinele ve en yakın boş oda.
 * Tüm zamanlar 0. günün 00.00'ından itibaren dakika cinsindendir. */
#ifndef RESERVLIB_H
#define RESERVLIB_H

#include "containers.h"
#include "graph.h"
#include "interval_tree.h"

/* ---- İş kuralları (tek yerde) ---- */
#define DAY_MIN         1440
#define OPEN_MIN        (8 * 60)          /* 08.00 */
#define CLOSE_MIN       (22 * 60)         /* 22.00 */
#define MIN_DURATION    60
#define MAX_DURATION    180
#define DAILY_LIMIT     180               /* öğrenci başına günlük toplam */
#define MAX_DAYS_AHEAD  7
#define CHECKIN_WINDOW  15
#define NOSHOW_LIMIT    3
#define NOSHOW_WINDOW   (30 * DAY_MIN)
#define BAN_DURATION    (7 * DAY_MIN)

#define NAME_LEN 40
#define CODE_LEN 12

typedef enum { RES_ACTIVE, RES_CHECKED_IN, RES_CANCELLED, RES_NO_SHOW } ResStatus;

typedef struct { int id, student_no, room_id, start, end; ResStatus status; } Reservation;

typedef struct {
    int id;
    char name[NAME_LEN];
    int capacity;
    int node;                      /* odanın graftaki düğümü */
    char code[CODE_LEN];           /* kapıdaki check-in kodu */
    ITNode *tree;                  /* odanın aktif rezervasyonları */
    Queue waitlist;                /* bekleme kayıtlarının indisleri */
} Room;

typedef struct {
    int no;
    char name[NAME_LEN];
    int noshow_times[NOSHOW_LIMIT];/* son 3 gelmemenin zamanı (dairesel) */
    int noshow_count, banned_until;
    int *res_ids;                  /* öğrencinin rezervasyonları (günlük limit için) */
    int res_count, res_cap;
} Student;

typedef struct { int student_no, room_id, start, end, active; } WaitEntry;

typedef struct {
    Room *rooms;       int nrooms, room_cap;
    Student *students; int nstudents, student_cap;
    Student **by_no;               /* numaraya göre sıralı (binary search) */
    Reservation *res;  int nres, res_cap;      /* res[id] doğrudan erişim */
    WaitEntry *wait;   int nwait, wait_cap;
    Graph *g;
    MinHeap upcoming;              /* (başlangıç, res_id) -> gelmeme kontrolü */
    Stack undo, redo;
    int now;                       /* simülasyon saati */
} Library;

typedef enum {
    OK, ERR_NO_STUDENT, ERR_NO_ROOM, ERR_DURATION, ERR_HOURS, ERR_PAST, ERR_TOO_FAR,
    ERR_DAILY_LIMIT, ERR_BANNED, ERR_CONFLICT, ERR_NOT_FOUND, ERR_NOT_OWNER,
    ERR_STARTED, ERR_CHECKIN_WINDOW, ERR_BAD_CODE, ERR_STATE, ERR_NOT_FULL, ERR_NOTHING,
    ERR_BUSY                       /* öğrencinin aynı saatte başka bir odada rezervasyonu var */
} Err;

typedef struct { int room_id; int dist; } RoomOption;   /* dist: metre */

/* ---- Kurulum ---- */
int  lib_init(Library *lib);                 /* 1 / 0; now = G0 08.00 */
void lib_free(Library *lib);
int  lib_add_room(Library *lib, int id, const char *name, int capacity, int node, const char *code);
int  lib_add_student(Library *lib, int no, const char *name);
void lib_index_students(Library *lib);       /* öğrenciler eklendikten sonra by_no'yu sıralar */
int  lib_restore_reservation(Library *lib, int id, int student_no, int room_id,
                             int start, int end, ResStatus status);   /* CSV'den yükleme */

/* ---- İşlemler ---- */
Err lib_check_slot(int start, int end);      /* yalnız süre ve açık saat kuralları */
Err lib_check_rules(Library *lib, int student_no, int room_id, int start, int end);
Err lib_reserve(Library *lib, int student_no, int room_id, int start, int end, int *out_id);
Err lib_cancel(Library *lib, int student_no, int res_id);
Err lib_checkin(Library *lib, int student_no, int res_id, const char *code);
Err lib_join_waitlist(Library *lib, int student_no, int room_id, int start, int end);
/* Gelmeme sayısını döndürür, zaman geri alınmak istenirse -1 */
int lib_advance_time(Library *lib, int new_now, int *assigned_from_waitlist);
Err lib_undo(Library *lib);
Err lib_redo(Library *lib);
int lib_nearest_free_rooms(Library *lib, int from_node, int start, int end, int min_cap,
                           RoomOption *out, int max_out);             /* Dijkstra + merge sort */

Student *lib_find_student(Library *lib, int no);                      /* binary search */
Room    *lib_find_room(Library *lib, int id);
const char *lib_strerror(Err e);
const char *lib_status_name(ResStatus s);

#endif
