# Bir rezervasyon sistemini aralık ağacı ve heap ile kurmak

Kütüphanedeki grup çalışma odasını düşünün. Biri 10.00–12.00 arasını almış. Siz 11.00–13.00 istiyorsunuz. Sistem bunu nasıl reddedecek?

Veri Yapıları dersinin final projesinde bu soruyu C ile yanıtladık. Kodun tamamı: https://github.com/mustafacebi/veri-yapilari

## Çakışma ne demek

Aralıkları yarı açık alıyoruz: `[başlangıç, bitiş)`. İki aralık şu koşulda çakışır:

```c
a.start < b.end && b.start < a.end
```

Böylece 10–12 ile 12–13 çakışmaz; arka arkaya rezervasyon yapılabilir.

## Neden doğrusal tarama yetmez

İlk akla gelen çözüm tüm rezervasyonları tek tek kontrol etmek. Bir odada 10 kayıt varsa sorun yok. Kayıt sayısı büyüdükçe süre aynı oranda büyür.

İkili arama ağacı başlangıç saatine göre arama yapmayı hızlandırır, ama iki eksiği var. Saatler sırayla eklenirse ağaç bir zincire döner. Ayrıca erken başlayan bir rezervasyon geç bitebilir; yalnız başlangıca bakmak yetmez.

İlk eksiği **AVL dengelemesi** çözüyor: her düğümde sol ve sağ alt ağacın yükseklik farkı en fazla 1.

## max_end fikri

İkinci eksik için her düğüme bir alan ekledik: alt ağacındaki en geç bitiş, `max_end`.

```c
const ITNode *n = root;
while (n) {
    if (n->start < end && start < n->end) return n->res_id;
    if (n->left && n->left->max_end > start) n = n->left;
    else                                     n = n->right;
}
return -1;
```

Sorgu her adımda tek bir yöne gider. Soldaki en geç bitiş bizim başlangıcımızdan önceyse solda çakışan hiçbir şey olamaz. Sonraysa sola gideriz; orada bulamazsak sağda da yoktur.

## Ölçtük

Aynı 10.000 sorguyu iki yöntemle çalıştırdık (Apple M2, `-O2`, 5 tekrar ortalaması):

| Odadaki rezervasyon | Aralık ağacı | Doğrusal tarama |
|---|---|---|
| 1.000 | 0,78 ms | 5,10 ms |
| 10.000 | 0,73 ms | 26,97 ms |
| 100.000 | 1,62 ms | 256,30 ms |

![Aralık ağacı ile doğrusal tarama, log ölçek](grafik_d1.png)

## Heap: gelmeyenler

Rezervasyon yapıp gelmeyenler için bir min-heap kullandık. En erken başlayan kayıt tepede. Saat ilerledikçe tepeden bakıyoruz: 15 dakika içinde check-in yapılmamışsa oda boşalıyor. İptal edilen kaydı heap'ten hemen silmiyoruz; çıktığında durumuna bakıp atlıyoruz.

## Ne öğrendik

Testlerimizin tamamı geçiyordu, ama bağımsız bir inceleme yine de dört hata buldu. Birinde, elle bozulmuş tek bir kayıt satırı sonraki rezervasyonların silinmesine yol açabiliyordu. Geçen test, doğru program demek değil.

Projeyi yapay zekâ asistanı (Claude Code) desteğiyle geliştirdik: kod, testler ve bu yazının taslağı onunla üretildi.
