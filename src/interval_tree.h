/* interval_tree.h - AVL ile dengelenen aralık ağacı.
 * Aralıklar yarı açıktır: [start, end). 10-12 ile 12-13 çakışmaz.
 * BST anahtarı (start, res_id); her düğüm alt ağacındaki en büyük bitişi
 * (max_end) tutar, çakışma sorgusu bu sayede O(log n) sürer. */
#ifndef INTERVAL_TREE_H
#define INTERVAL_TREE_H

typedef struct node {
    int start, end;              /* [start, end) dakika */
    int max_end;                 /* alt ağaçtaki en büyük bitiş */
    int res_id;
    int height;                  /* NULL için -1, yaprak için 0 */
    struct node *left, *right;
} ITNode;

ITNode *it_insert(ITNode *root, int start, int end, int res_id);      /* O(log n) */
ITNode *it_delete(ITNode *root, int start, int res_id);               /* O(log n) */
int     it_find_overlap(const ITNode *root, int start, int end);      /* res_id ya da -1, O(log n) */
int     it_count_overlaps(const ITNode *root, int start, int end);
void    it_inorder(const ITNode *root, void (*visit)(const ITNode *, void *), void *ctx);
int     it_height(const ITNode *root);
int     it_size(const ITNode *root);
int     it_is_valid(const ITNode *root);   /* AVL + BST + max_end doğrulaması */
void    it_free(ITNode *root);

#endif
