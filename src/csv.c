#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "csv.h"

#define LINE_LEN 256
#define MAX_FIELDS 8

/* Satırı virgüllerden yerinde böler, alan sayısını döndürür */
static int split(char *line, char *f[MAX_FIELDS])
{
    line[strcspn(line, "\r\n")] = '\0';
    int n = 0;
    char *p = line;
    while (n < MAX_FIELDS) {
        f[n++] = p;
        p = strchr(p, ',');
        if (!p) break;
        *p++ = '\0';
    }
    return n;
}

/* Metnin tamamı bir tam sayıysa 1 */
static int to_int(const char *s, int *out)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < -2000000000L || v > 2000000000L) return 0;
    *out = (int)v;
    return 1;
}

/* Bir satırı işleyen fonksiyon; 0 dönerse satır hatalı sayılır */
typedef int (*row_fn)(Library *lib, char *f[], int n);

/* Başlığı atlayıp her satırı işler. Dosya açılamazsa -1, yoksa hatalı satır sayısı */
static int read_file(Library *lib, const char *path, row_fn handle)
{
    FILE *fp = fopen(path, "r");
    if (!fp) {
        fprintf(stderr, "Dosya açılamadı: %s\n", path);
        return -1;
    }
    char line[LINE_LEN];
    char *f[MAX_FIELDS];
    int lineno = 0, bad = 0;
    while (fgets(line, sizeof line, fp)) {
        if (++lineno == 1 || line[0] == '\n' || line[0] == '\r') continue;
        int n = split(line, f);
        if (!handle(lib, f, n)) {
            fprintf(stderr, "%s: %d. satır hatalı, atlandı\n", path, lineno);
            bad++;
        }
    }
    fclose(fp);
    return bad;
}

/* N,ad   ya da   E,ad1,ad2,metre */
static int graph_row(Library *lib, char *f[], int n)
{
    if (n >= 2 && strcmp(f[0], "N") == 0)
        return graph_add_node(lib->g, f[1]) >= 0;
    int w;
    if (n >= 4 && strcmp(f[0], "E") == 0 && to_int(f[3], &w))
        return graph_add_edge(lib->g, graph_find_node(lib->g, f[1]),
                              graph_find_node(lib->g, f[2]), w);
    return 0;
}

/* id,name,capacity,node,code */
static int room_row(Library *lib, char *f[], int n)
{
    int id, cap, node;
    if (n < 5 || !to_int(f[0], &id) || !to_int(f[2], &cap)) return 0;
    node = graph_find_node(lib->g, f[3]);
    return node >= 0 && lib_add_room(lib, id, f[1], cap, node, f[4]);
}

/* no,name */
static int student_row(Library *lib, char *f[], int n)
{
    int no;
    return n >= 2 && to_int(f[0], &no) && lib_add_student(lib, no, f[1]);
}

/* id,student_no,room_id,start,end,status */
static int reservation_row(Library *lib, char *f[], int n)
{
    int id, no, room, start, end;
    if (n < 6 || !to_int(f[0], &id) || !to_int(f[1], &no) || !to_int(f[2], &room) ||
        !to_int(f[3], &start) || !to_int(f[4], &end))
        return 0;
    for (int s = RES_ACTIVE; s <= RES_NO_SHOW; s++)
        if (strcmp(f[5], lib_status_name((ResStatus)s)) == 0)
            return lib_restore_reservation(lib, id, no, room, start, end, (ResStatus)s);
    return 0;
}

int csv_load_static(Library *lib, const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s/graph.csv", dir);          /* önce graf: odalar düğüm arar */
    if (read_file(lib, path, graph_row) < 0) return 0;
    snprintf(path, sizeof path, "%s/rooms.csv", dir);
    if (read_file(lib, path, room_row) < 0) return 0;
    snprintf(path, sizeof path, "%s/students.csv", dir);
    if (read_file(lib, path, student_row) < 0) return 0;
    lib_index_students(lib);
    return lib->nrooms > 0 && lib->nstudents > 0;
}

int csv_load_reservations(Library *lib, const char *path)
{
    return read_file(lib, path, reservation_row);
}

/* Önce geçici dosyaya yazıp sonra adını değiştirir: yarım kayıt kalmaz */
int csv_save_reservations(const Library *lib, const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *fp = fopen(tmp, "w");
    if (!fp) return 0;
    fprintf(fp, "id,student_no,room_id,start,end,status\n");
    for (int i = 0; i < lib->nres; i++) {
        const Reservation *r = &lib->res[i];
        fprintf(fp, "%d,%d,%d,%d,%d,%s\n", r->id, r->student_no, r->room_id,
                r->start, r->end, lib_status_name(r->status));
    }
    int ok = !ferror(fp);
    if (fclose(fp) != 0) ok = 0;
    if (!ok) {
        remove(tmp);
        return 0;
    }
#ifdef _WIN32
    /* Windows'ta rename, hedef dosya varsa başarısız olur; önce eskisi silinir.
     * rename yine başarısız olursa veri .tmp dosyasında kalır. */
    remove(path);
#endif
    return rename(tmp, path) == 0;
}
