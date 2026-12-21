# ReservLib-DS

Kütüphane grup çalışma odası rezervasyonunu veri yapıları üzerine kuran, C11 ile yazılmış bir komut satırı uygulaması. Yalnızca standart C kütüphanesi kullanılır; tüm veri yapıları ve algoritmalar (sıralama ve arama dahil) elle yazılmıştır.

## Derleme ve çalıştırma

Gerekenler: `gcc` (macOS'te Apple clang) ve `make`. Komutlar proje klasöründen çalıştırılır.

Apple clang 21 (macOS) ve clang (Linux x86_64, Ubuntu/WSL) ile uyarısız derlenip tüm testleri geçti. GNU gcc ile denenmedi.

```sh
make                  # ./reservlib programını derler
./reservlib           # menülü arayüz
./reservlib --demo    # kullanıcı girişi beklemeden örnek senaryo
make test             # birim testleri + T1-T18 kabul testleri
make bench            # D1-D6 ölçümleri -> docs/bench_results.csv
make asan             # testleri ve demoyu bellek hatası denetimiyle çalıştırır
make clean
```

Bellek sızıntısı denetimi:

```sh
leaks --atExit -- ./reservlib --demo           # macOS
valgrind --leak-check=full ./reservlib --demo  # Linux
```

### Windows

En kolay yol WSL (Ubuntu) içinde yukarıdaki komutları çalıştırmaktır. MinGW-w64 ile de derlenebilir; `make` yoksa:

```sh
gcc -std=c11 -Wall -Wextra -O2 -o reservlib.exe src/main.c src/containers.c src/interval_tree.c src/graph.c src/sort.c src/reservlib.c src/csv.c
```

Program çıktısı UTF-8'dir. Türkçe karakterlerin konsolda doğru görünmesi için çalıştırmadan önce `chcp 65001` komutunu verin.

Zaman girişi `gün saat` biçimindedir: `1 14` = 1. gün 14.00. Simülasyon G0 08.00'de başlar; saat yalnızca menüdeki 6. seçenekle ilerler.

### Örnek kullanım

```text
Seçim: 2
Öğrenci no: 22010001
Oda no: 1
Başlangıç (gün saat): 1 10
Süre (saat): 2
Tamam
```

## Özellikler ve veri yapıları

| Özellik | Veri yapısı / algoritma |
|---|---|
| Çakışma kontrolü, rezervasyon, iptal | AVL ile dengelenen aralık ağacı (oda başına bir ağaç) |
| Bekleme listesi | Bağlı liste kuyruk (FIFO) |
| Gelmeme kontrolü ve ceza | Min-heap, tembel silme |
| Geri al / yinele | İki yığın |
| En yakın boş oda | Ağırlıklı graf + heap'li Dijkstra + merge sort |
| En az geçişli yol | BFS |
| Erişilebilirlik | Özyinelemeli DFS |
| Sıralı listeleme | Merge, quick, heap sort |
| Öğrenci arama | Sıralı işaretçi dizisi + binary search |

## Klasör yapısı

```text
src/    containers, interval_tree, sort, graph  (veri yapıları, iş kuralından habersiz)
        reservlib                               (iş kuralları)
        csv, main                               (dosyalar ve arayüz)
tests/  test_main.c
bench/  bench.c
data/   graph.csv, rooms.csv, students.csv, reservations.csv (uydurma veri)
docs/   ölçüm sonuçları, grafikler, ANLATIM.md, proje raporu (.docx)
```

## Ölçüm sonuçları

Apple M2, 8 GB RAM, macOS 27.2, `-O2`, 5 tekrar ortalaması. Tam liste: `docs/bench_results.csv`.

| Deney | Büyük girdi | Sonuç |
|---|---|---|
| D1: 10.000 çakışma sorgusu | n = 100.000 | aralık ağacı 1,6 ms, doğrusal tarama 256 ms |
| D2: sıralı eklemede yükseklik | n = 100.000 | AVL 16, dengesiz BST 99.999 |
| D3: rastgele veri sıralama | N = 10.000 | merge 0,57 ms, quick 0,60 ms, heap 0,47 ms, bubble 129 ms |
| D4: 100.000 arama | S = 100.000 | binary 9,8 ms, linear 4451 ms |
| D5: Dijkstra, E ≈ 4V | V = 20.000 | heap 3,4 ms, dizi 369 ms |
| D6: n push + n pop | n = 1.000.000 | 76 ms |

Tartışılacak noktalar:

- D4'te binary search tam sabit kalmıyor (3,2 → 9,8 ms): adım sayısı log S ile artıyor, büyük dizide önbellek ıskaları da ekleniyor.
- D3'te bubble sort sıralı girdide çok hızlı, çünkü yer değiştirme olmayan turda duruyor (en iyi durum O(N)).

![D1](docs/grafik_d1.png)
![D3](docs/grafik_d3.png)
![D5](docs/grafik_d5.png)

## Sistem işlemlerinin karmaşıklığı

Veri yapılarının kendi işlemleri başlangıç raporundaki 5.1 tablosuyla aynıdır (ek olarak: bubble sort'un en iyi durumu O(N)). Sistem işlemlerinin koddaki maliyeti aşağıdadır.

n: odadaki rezervasyon, N: toplam rezervasyon (heap), S: öğrenci, r: öğrencinin kendi rezervasyonu, R: oda, k: odanın kuyruk uzunluğu, w: tüm bekleme kayıtları, V, E: graf.

| İşlem | Zaman | Ek alan |
|---|---|---|
| Rezervasyon yap (A) | O(log S + R + r + log n + log N) | O(1) amortize |
| İptal + bekleme listesi (B) | O(R + log n + k·A) | O(1) |
| Bekleme listesine gir | O(log S + R + r + log n + w) | O(1) amortize |
| Check-in | O(R) | O(1) |
| Saati ilerlet | O(m·(log N + B)); m: heap'ten çıkan kayıt (eski kayıtlar dahil) | O(1) |
| En yakın boş oda | O((V + E) log V + R log n + R log R) | O(V + E + R) |
| Geri al / yinele | iptal eden yönde B, geri getiren yönde A | O(1) |

## Başlangıç raporundan farklar ve netleştirmeler

- Döndürme fonksiyonlarının adı ders notundaki gibi `rightRotate` / `leftRotate`.
- Günlük 3 saat kontrolü için her öğrenci kendi rezervasyon listesini tutar. Karmaşıklık, öğrencinin toplam rezervasyon sayısıyla doğrusaldır (başlangıç raporunda `N_gün`).
- Bir öğrenci aynı saatte iki farklı odada rezervasyon tutamaz (`ERR_BUSY`). Kontrol aynı rezervasyon listesi üzerinden yapılır; bekleme listesi ve geri al da bu kurala uyar.
- Oda araması doğrusaldır, O(R); sistem işlemlerinin karmaşıklığında bu terim yer alır (R = 9 olduğu için pratikte sabit).
- Geri alma, iptal kurallarına uyar (başlamış ya da check-in yapılmış rezervasyon geri alınamaz). Reddedilen işlem yığından atılır. Geri almayla boşalan oda bekleme listesine verilir.
- Yer açılınca kuyruktaki her kayıt sırayla bir kez denenir; kurallara uyan herkes FIFO sırasıyla yer alır.
- `RoomOption` yapısı başlangıç raporunda tanımsızdı: `{ room_id, dist }`.

## Bilinen kısıtlar

- Yalnız rezervasyonlar kaydedilir. Simülasyon saati, gelmeme geçmişi, yasaklar, bekleme listesi ve geri al yığınları program kapanınca silinir (CSV biçiminde bunlar için sütun yok).
- Gelmeme ile boşalan dilim, **aynı başlangıç saatini** bekleyen öğrenciye verilemez: 15 dakika geçtiği için başlangıç artık geçmiştedir ve "geçmiş saat seçilemez" kuralı uygulanır. Kuyruk yalnızca daha geç başlayan istekler için işe yarar.
- CSV alanlarında virgül desteklenmez.
- Grafik arayüz yoktur.
