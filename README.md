# Multithreaded WAV Audio Filter

Çok kanallı WAV ses dosyalarını paralel işleme ile filtreleyebilen cross-platform bir ses işleme uygulaması.

## Özellikler

- ✅ **Cross-platform**: Windows ve Linux desteği
- ✅ **Multithreading**: Her ses kanalı paralel olarak işlenir
- ✅ **Low-pass filtre**: Konvolüsyon tabanlı filtreleme
- ✅ **Çoklu kanal desteği**: Stereo ve multi-channel ses dosyaları
- ✅ **WAV format desteği**: 16-bit PCM WAV dosyaları

## Nasıl Çalışır?

Program aşağıdaki adımları gerçekleştirir:

1. **WAV Dosyası Okuma**: Header ve ses verisi okunur
2. **Kanal Ayrıştırma**: Stereo/multi-channel verisi ayrı kanallara bölünür
3. **Normalizasyon**: 16-bit integer değerler float'a dönüştürülür
4. **Paralel Konvolüsyon**: Her kanal ayrı thread'de low-pass filtre ile işlenir
5. **WAV Dosyası Yazma**: Filtrelenmiş ses `filtered_output.wav` olarak kaydedilir

## Derleme

### Windows (MinGW/GCC)
```bash
gcc -o main.exe main.c -O2
```

### Linux
```bash
gcc -o main main.c -pthread -O2
```

## Kullanım

```bash
# Windows
.\main.exe .\audio.wav

# Linux
./main ./audio.wav
```

Program çalıştırıldıktan sonra `filtered_output.wav` dosyası oluşturulur.

## Teknik Detaylar

### Multithreading Yapısı

- **Windows**: Windows API (`CreateThread`, `WaitForMultipleObjects`)
- **Linux**: POSIX threads (`pthread_create`, `pthread_join`)

Her ses kanalı için ayrı bir thread oluşturulur ve konvolüsyon işlemi paralel olarak gerçekleştirilir. Bu sayede çok çekirdekli işlemcilerden maksimum verim alınır.

### Filtre Özellikleri

- **Filtre Tipi**: Low-pass (alçak geçiren)
- **Filtre Boyutu**: 100 örnek
- **Algoritma**: Doğrudan konvolüsyon (O(N*M))

## Performans

Multithreading sayesinde:
- 2 kanallı (stereo) ses: ~2x hızlanma
- 4 kanallı ses: ~4x hızlanma
- N kanallı ses: ~Nx hızlanma (CPU çekirdek sayısına bağlı)

## Gereksinimler

- C derleyici (GCC, MinGW, Clang)
- Windows: Windows API desteği
- Linux: pthread kütüphanesi
- 16-bit PCM WAV formatında ses dosyası

## Örnek Çıktı

```
Islem tamamlandi (multithreaded). 10226069 ornek 10226168 ornege yukseltildi.
```

## Lisans

Bu proje eğitim amaçlı geliştirilmiştir.

## Notlar

- Konvolüsyon işlemi sırasında örnek sayısı artar: `yeni_boyut = orjinal_boyut + filtre_boyutu - 1`
- Sadece 16-bit PCM WAV dosyaları desteklenmektedir
- Büyük dosyaların işlenmesi fazla bellek gerektirebilir
