#include <limits.h>
#include <stdlib.h>
#include "interval_tree.h"

/* ---------------- Yardımcılar ---------------- */

static int height_of(const ITNode *n)  { return n ? n->height : -1; }
static int max_end_of(const ITNode *n) { return n ? n->max_end : INT_MIN; }
static int max2(int a, int b)          { return a > b ? a : b; }

/* Çocuklar değişince düğümün height ve max_end alanlarını yeniden hesaplar */
static void update(ITNode *n)
{
    n->height  = 1 + max2(height_of(n->left), height_of(n->right));
    n->max_end = max2(n->end, max2(max_end_of(n->left), max_end_of(n->right)));
}

static int get_balance(const ITNode *n)
{
    return n ? height_of(n->left) - height_of(n->right) : 0;
}

/*      y              x
 *     / \            / \
 *    x   C   ==>    A   y
 *   / \                / \
 *  A   B              B   C          */
static ITNode *rightRotate(ITNode *y)
{
    ITNode *x = y->left;
    y->left = x->right;
    x->right = y;
    update(y);                   /* önce aşağıda kalan güncellenir */
    update(x);
    return x;
}

static ITNode *leftRotate(ITNode *x)
{
    ITNode *y = x->right;
    x->right = y->left;
    y->left = x;
    update(x);
    update(y);
    return y;
}

/* Dört dengesizlik durumu: LL, LR, RR, RL */
static ITNode *rebalance(ITNode *n)
{
    update(n);
    int balance = get_balance(n);

    if (balance > 1) {                               /* sol ağır */
        if (get_balance(n->left) < 0)                /* LR */
            n->left = leftRotate(n->left);
        return rightRotate(n);                       /* LL */
    }
    if (balance < -1) {                              /* sağ ağır */
        if (get_balance(n->right) > 0)               /* RL */
            n->right = rightRotate(n->right);
        return leftRotate(n);                        /* RR */
    }
    return n;
}

/* Anahtar karşılaştırma: önce başlangıç, eşitse rezervasyon numarası */
static int key_cmp(int start, int res_id, const ITNode *n)
{
    if (start != n->start)   return start < n->start ? -1 : 1;
    if (res_id != n->res_id) return res_id < n->res_id ? -1 : 1;
    return 0;
}

/* ---------------- Ekleme ve silme ---------------- */

ITNode *it_insert(ITNode *root, int start, int end, int res_id)
{
    if (!root) {
        ITNode *n = malloc(sizeof *n);
        if (!n) abort();         /* bellek yoksa ağaç tutarsız kalmasın */
        n->start = start;
        n->end = n->max_end = end;
        n->res_id = res_id;
        n->height = 0;
        n->left = n->right = NULL;
        return n;
    }
    int c = key_cmp(start, res_id, root);
    if (c < 0)      root->left  = it_insert(root->left, start, end, res_id);
    else if (c > 0) root->right = it_insert(root->right, start, end, res_id);
    else            return root; /* aynı anahtar zaten var */
    return rebalance(root);
}

ITNode *it_delete(ITNode *root, int start, int res_id)
{
    if (!root) return NULL;
    int c = key_cmp(start, res_id, root);
    if (c < 0) {
        root->left = it_delete(root->left, start, res_id);
    } else if (c > 0) {
        root->right = it_delete(root->right, start, res_id);
    } else if (!root->left || !root->right) {        /* en fazla bir çocuk */
        ITNode *child = root->left ? root->left : root->right;
        free(root);
        return child;
    } else {                                         /* iki çocuk */
        ITNode *succ = root->right;                  /* sağ alt ağacın en küçüğü */
        while (succ->left) succ = succ->left;
        root->start = succ->start;
        root->end = succ->end;
        root->res_id = succ->res_id;
        root->right = it_delete(root->right, succ->start, succ->res_id);
    }
    return rebalance(root);
}

/* ---------------- Sorgular ---------------- */

/* Tek bir kök-yaprak yolu izlenir: sol alt ağaçta max_end > start ise
 * sola, değilse sağa gidilir. */
int it_find_overlap(const ITNode *root, int start, int end)
{
    const ITNode *n = root;
    while (n) {
        if (n->start < end && start < n->end) return n->res_id;
        if (n->left && n->left->max_end > start) n = n->left;
        else                                     n = n->right;
    }
    return -1;
}

int it_count_overlaps(const ITNode *root, int start, int end)
{
    if (!root || root->max_end <= start) return 0;   /* bu alt ağaçta çakışma olamaz */
    int count = it_count_overlaps(root->left, start, end);
    if (root->start < end) {
        if (start < root->end) count++;
        count += it_count_overlaps(root->right, start, end);
    }
    return count;
}

void it_inorder(const ITNode *root, void (*visit)(const ITNode *, void *), void *ctx)
{
    if (!root) return;
    it_inorder(root->left, visit, ctx);
    visit(root, ctx);
    it_inorder(root->right, visit, ctx);
}

int it_height(const ITNode *root)
{
    return height_of(root);
}

int it_size(const ITNode *root)
{
    return root ? 1 + it_size(root->left) + it_size(root->right) : 0;
}

/* lo ve hi: bu alt ağaçtaki anahtarların kesin sınırları */
static int valid_rec(const ITNode *n, const ITNode *lo, const ITNode *hi)
{
    if (!n) return 1;
    if (lo && key_cmp(n->start, n->res_id, lo) <= 0) return 0;
    if (hi && key_cmp(n->start, n->res_id, hi) >= 0) return 0;
    if (n->height != 1 + max2(height_of(n->left), height_of(n->right))) return 0;
    if (get_balance(n) < -1 || get_balance(n) > 1) return 0;
    if (n->max_end != max2(n->end, max2(max_end_of(n->left), max_end_of(n->right)))) return 0;
    return valid_rec(n->left, lo, n) && valid_rec(n->right, n, hi);
}

int it_is_valid(const ITNode *root)
{
    return valid_rec(root, NULL, NULL);
}

void it_free(ITNode *root)
{
    if (!root) return;
    it_free(root->left);
    it_free(root->right);
    free(root);
}
