# Sunumda anlatman gereken üç konu

## 1. AVL döndürmeleri (`src/interval_tree.c`)

**Sorun:** İkili arama ağacına saatleri sırayla eklersen (08, 09, 10, ...) her düğüm sağa gider ve ağaç bir bağlı listeye döner. Arama O(n) olur.

**AVL kuralı:** Her düğümde sol ve sağ alt ağacın yükseklik farkı en fazla 1 olmalı. Boş ağacın yüksekliği -1, yaprağın 0.

Ekleme ya da silmeden sonra, özyinelemeden geri dönerken her düğümde `rebalance` çalışır:

| Durum | Ne oldu | Çözüm |
|---|---|---|
| LL | sol çocuğun solu uzadı | `rightRotate` |
| RR | sağ çocuğun sağı uzadı | `leftRotate` |
| LR | sol çocuğun sağı uzadı | önce çocuğa `leftRotate`, sonra `rightRotate` |
| RL | sağ çocuğun solu uzadı | önce çocuğa `rightRotate`, sonra `leftRotate` |

Örnek (RR): 8, 9, 10 sırayla eklenirse

```text
  8                    9
   \                  / \
    9      ==>       8   10
     \
      10
```

Döndürme yalnızca birkaç işaretçiyi değiştirir (O(1)) ve sıralamayı bozmaz.

## 2. `max_end` ve çakışma sorgusu

Aralıklar yarı açıktır: `[10, 12)`. İki aralık şu koşulda çakışır: `a.start < b.end && b.start < a.end`. Bu yüzden 10-12 ile 12-13 çakışmaz.

Ağaç başlangıç saatine göre sıralıdır, ama bu tek başına yetmez: erken başlayan bir rezervasyon geç bitebilir. Bu yüzden her düğüm ek olarak **alt ağacındaki en büyük bitiş saatini** (`max_end`) tutar.

`it_find_overlap` her adımda tek bir yöne gider:

1. Düğümün aralığı sorguyla çakışıyorsa bitti.
2. Sol alt ağacın `max_end` değeri sorgunun başlangıcından büyükse sola git.
3. Değilse sağa git (soldaki hiçbir rezervasyon sorgu başlayana kadar sürmüyor).

**"Sola gidip bulamazsak sağı kaçırmış olmaz mıyız?"** (hoca bunu sorabilir) Hayır. Solda, bitişi sorgu başlangıcından büyük bir aralık X var. X çakışmıyorsa tek sebep, X'in sorgu bittikten sonra başlamasıdır. Sağdaki her aralık X'ten de geç başlar, yani onlar da çakışamaz.

Döndürmede `update` önce aşağıda kalan düğüme, sonra yukarı çıkana uygulanır; böylece `max_end` hep doğru kalır.

## 3. Dijkstra (`src/graph.c`)

Amaç: bir düğümden diğer hepsine en kısa **metre** mesafesi.

1. Başlangıcın mesafesi 0, diğerlerininki sonsuz.
2. Henüz kesinleşmemiş en yakın düğümü al.
3. Komşuları için "bu düğümden geçersem daha kısa mı?" diye bak (gevşetme). Kısaysa güncelle ve `prev` ile nereden geldiğini yaz.
4. Düğüm kalmayana kadar tekrarla.

İki sürümün farkı 2. adımda: dizi sürümü en yakını her seferinde tüm diziyi tarayarak bulur (O(V²)), heap sürümü tepeden alır (O((V+E) log V)). Heap'te eski kayıt silinmez; çıkınca `it.key > dist[u]` ise atlanır (tembel silme).

**BFS ile farkı:** BFS metreye bakmaz, kenar sayar. Örnek veride giriş → Oda 101 için BFS asansör yolunu (4 geçiş), Dijkstra merdiven yolunu (5 geçiş, 44 m) seçer.

## Kendini sına

1. 10, 12, 11 sırayla eklenirse hangi döndürme durumu oluşur?
2. `it_find_overlap` içinde `max_end > start` yerine `>=` yazsak ne olurdu?
3. Dijkstra negatif ağırlıklı kenarla neden çalışmaz?
