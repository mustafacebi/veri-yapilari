/* sort.h - İşaretçi dizileri üzerinde sıralama ve arama.
 * cmp, qsort'takine benzer: a<b için negatif, a==b için 0, a>b için pozitif.
 * Karşılaştırıcıya dizideki işaretçinin kendisi (elemanın adresi) verilir. */
#ifndef SORT_H
#define SORT_H

typedef int (*cmp_fn)(const void *, const void *);

void merge_sort (void **a, int n, cmp_fn cmp);   /* O(n log n), kararlı */
void quick_sort (void **a, int n, cmp_fn cmp);   /* ort. O(n log n) */
void heap_sort  (void **a, int n, cmp_fn cmp);   /* O(n log n), yerinde */
void bubble_sort(void **a, int n, cmp_fn cmp);   /* O(n^2), karşılaştırma için */

/* Bulunan indisi, yoksa -1 döndürür */
int binary_search(void *const *a, int n, const void *key, cmp_fn cmp);  /* sıralı dizide O(log n) */
int linear_search(void *const *a, int n, const void *key, cmp_fn cmp);  /* O(n) */

#endif
