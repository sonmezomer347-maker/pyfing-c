# pyfing-c
parmak izi iyileştirme projesi
# 1. Sıfırdan Kurulum Adımları (MSYS2 / MinGW64 & NBIS)

Projenin Windows ortamında derlenebilmesi ve ham görüntü dönüştürme araçlarının (`raw2...` / `...2raw`) kullanılabilmesi için aşağıdaki kurulum adımları sırasıyla uygulanmıştır:

### Adım 1: MSYS2 Kurulumu ve Paket Güncellemesi
1. Windows için [MSYS2](https://www.msys2.org/) kuruldu ve **MSYS2 MINGW64** terminali açıldı.

2. Temel paket veritabanı ve sistem bileşenleri güncellendi:
pacman -S --noconfirm mingw-w64-x86_64-gcc make cmake mingw-w64-x86_64-libtiff mingw-w64-x86_64-libjpeg-turbo mingw-w64-x86_64-libpng zlib-devel
3. Kurulum sonrasında elde edilen temel görüntü dönüştürme araçları (tiff2raw.exe, bmp2raw.exe, raw2bmp.exe) proje bin/ dizinine aktarıldı.
4. 2. Yardımcı Görüntü Dönüştürme Araçları (raw2... / ...2raw)
   3. Geliştirilen tüm C araçları, NBIS paketindeki yardımcı dönüştürücülerle aynı stdin/stdout standardını takip eder:

tiff2raw / bmp2raw: .tif veya .bmp formatındaki parmak izi görüntülerinin dosya başlıklarını ayırarak saf 8-bit gri tonlamalı ham (raw) piksel dizisini standart çıkışa (stdout) aktarır.

raw2bmp: Standart girişten (stdin) aldığı 8-bit gri tonlamalı ham piksel akışına --width (-w) ve --height (-h) değerlerine uygun BMP dosya başlığı ekleyerek görüntülenebilir .bmp dosyası üretir.

3. Geliştirilen Parmak İzi İyileştirme Modülleri (pyfing C Uyarlaması)

 Tüm modüllerde sabitler, filtre çekirdekleri ve çıktı değer aralıkları pyfing referans implementasyonu ile birebir aynı olacak şekilde kodlanmıştır
 1:Segmentation (segmentation) — GMFS (Gradient-Magnitude Fingerprint Segmentation)Sobel gradyan büyüklüğü ve Gauss yumuşatma ($\sigma = 13/3$) ile sırt bölgesi yoğunluğunu hesaplar.
 2:Orientation Field Estimation (orientation) — GBFOE (Gradient-Based Fingerprint Orientation Estimation)Ön plan pikselleri üzerinde [19, 81] yüzdelik dilim kontrast germe, Gauss ($\sigma = 1.25$) ve $5 \times 5$ medyan filtreleme uygular.

 3:Ridge Frequency Estimation (frequency) — XSFFE (X-Signature Fingerprint Frequency Estimation)Yerel sırt yönelimine dik $23 \times 43$ boyutlu yönlendirilmiş pencereler boyunca X-imzası (X-signature) profillerini çıkarır.
 4:Gabor Enhancement (gabor) — GBFEN (Gabor-Based Fingerprint Enhancement)$12$ farklı yönelim ve $[5, 16]$ aralığında $7$ farklı periyottan oluşan toplam 84 ön-hesaplı sıfır-ortalamalı Gabor filtresi bankası kullanır.
 4. Girdi / Çıktı Standardı
Tüm araçlar ham (raw) görüntü verisini standart girişten (stdin) alır ve sonucunu standart çıkışa (stdout) verir.

Görüntü boyutları --width / --height (veya -w / -h) argümanlarıyla verilir. Argüman verilmediği durumda araçlar stdin akışının ilk 8 baytından (uint32_t genişlik ve yükseklik) boyut bilgisini otomatik olarak okur.


.Klasör Yapısı
├── src/
│   ├── segmentation/
│   │   └── segmentation.c
│   ├── orientation_field_estimation/
│   │   └── orientation_field_estimation.c
│   ├── frequency_estimation/
│   │   └── frequency_estimation.c
│   └── gabor_filter/
│       └── gabor_filter.c
├── nbis_install.png
├── .gitignore
└── README.md
