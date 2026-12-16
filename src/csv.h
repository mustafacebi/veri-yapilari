/* csv.h - data/ klasöründeki CSV dosyalarını okuma ve yazma.
 * Alanlarda virgül desteklenmez. İlk satır başlıktır. */
#ifndef CSV_H
#define CSV_H

#include "reservlib.h"

/* graph.csv, rooms.csv, students.csv. Başarıda 1; hatada stderr'e yazar, 0 döner */
int csv_load_static(Library *lib, const char *dir);
/* Reddedilen satır sayısını döndürür (0: tamamı yüklendi), dosya açılamazsa -1.
 * id'ler sıralı olmak zorunda olduğu için hatalı bir satır sonrakileri de reddettirir;
 * 0'dan büyük sonuçta dosyanın üzerine yazılmamalıdır. */
int csv_load_reservations(Library *lib, const char *path);
int csv_save_reservations(const Library *lib, const char *path);

#endif
