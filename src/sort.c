#include <stdlib.h>
#include <string.h>
#include "sort.h"

static void swap(void **a, int i, int j)
{
    void *t = a[i];
    a[i] = a[j];
    a[j] = t;
}

/* ================= Merge sort ================= */

/* [lo, hi) aralığını sıralar; tmp yardımcı dizidir */
static void merge_rec(void **a, void **tmp, int lo, int hi, cmp_fn cmp)
{
    if (hi - lo < 2) return;
    int mid = lo + (hi - lo) / 2;
    merge_rec(a, tmp, lo, mid, cmp);
    merge_rec(a, tmp, mid, hi, cmp);

    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi)                       /* <= : eşitlerde sol önce (kararlı) */
        tmp[k++] = cmp(a[i], a[j]) <= 0 ? a[i++] : a[j++];
    while (i < mid) tmp[k++] = a[i++];
    while (j < hi)  tmp[k++] = a[j++];
    memcpy(a + lo, tmp + lo, (size_t)(hi - lo) * sizeof *a);
}

void merge_sort(void **a, int n, cmp_fn cmp)
{
    if (n < 2) return;
    void **tmp = malloc((size_t)n * sizeof *tmp);
    if (!tmp) abort();
    merge_rec(a, tmp, 0, n, cmp);
    free(tmp);
}

/* ================= Quick sort ================= */

/* Üçün ortancası pivot + Hoare bölmesi. Küçük parçaya özyineleme yapılıp
 * büyük parça döngüde işlendiği için yığın derinliği O(log n) kalır. */
static void quick_rec(void **a, int lo, int hi, cmp_fn cmp)
{
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (cmp(a[mid], a[lo]) < 0) swap(a, mid, lo);
        if (cmp(a[hi], a[lo]) < 0)  swap(a, hi, lo);
        if (cmp(a[hi], a[mid]) < 0) swap(a, hi, mid);
        void *pivot = a[mid];

        int i = lo - 1, j = hi + 1;
        for (;;) {
            do i++; while (cmp(a[i], pivot) < 0);
            do j--; while (cmp(a[j], pivot) > 0);
            if (i >= j) break;
            swap(a, i, j);
        }
        if (j - lo < hi - j) {
            quick_rec(a, lo, j, cmp);
            lo = j + 1;
        } else {
            quick_rec(a, j + 1, hi, cmp);
            hi = j;
        }
    }
}

void quick_sort(void **a, int n, cmp_fn cmp)
{
    quick_rec(a, 0, n - 1, cmp);
}

/* ================= Heap sort ================= */

/* Max-heap: i düğümünü doğru yerine indirir */
static void sift_down(void **a, int i, int n, cmp_fn cmp)
{
    while (2 * i + 1 < n) {
        int c = 2 * i + 1;
        if (c + 1 < n && cmp(a[c + 1], a[c]) > 0) c++;
        if (cmp(a[i], a[c]) >= 0) return;
        swap(a, i, c);
        i = c;
    }
}

void heap_sort(void **a, int n, cmp_fn cmp)
{
    for (int i = n / 2 - 1; i >= 0; i--) sift_down(a, i, n, cmp);
    for (int end = n - 1; end > 0; end--) {
        swap(a, 0, end);              /* en büyük sona */
        sift_down(a, 0, end, cmp);
    }
}

/* ================= Bubble sort ================= */

void bubble_sort(void **a, int n, cmp_fn cmp)
{
    for (int pass = 0; pass < n - 1; pass++) {
        int swapped = 0;
        for (int i = 0; i < n - 1 - pass; i++)
            if (cmp(a[i], a[i + 1]) > 0) {
                swap(a, i, i + 1);
                swapped = 1;
            }
        if (!swapped) break;          /* zaten sıralı */
    }
}

/* ================= Arama ================= */

int binary_search(void *const *a, int n, const void *key, cmp_fn cmp)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int c = cmp(a[mid], key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1;
        else       hi = mid - 1;
    }
    return -1;
}

int linear_search(void *const *a, int n, const void *key, cmp_fn cmp)
{
    for (int i = 0; i < n; i++)
        if (cmp(a[i], key) == 0) return i;
    return -1;
}
