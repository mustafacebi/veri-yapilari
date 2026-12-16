/* csv.h - data/ klasöründeki CSV dosyalarını okuma ve yazma.
 * Alanlarda virgül desteklenmez. İlk satır başlıktır. */
#ifndef CSV_H
#define CSV_H

#include "reservlib.h"

/* graph.csv, rooms.csv, students.csv. Başarıda 1; hatada stderr'e yazar, 0 döner */
int csv_load_static(Library *lib, const char *dir);
/* Dosyadaki hatalı satırlar atlanır; dosya açılamazsa 0 */
int csv_load_reservations(Library *lib, const char *path);
int csv_save_reservations(const Library *lib, const char *path);

#endif
