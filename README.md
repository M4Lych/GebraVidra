# DreamsGVidra

Dreams Menu + GVidra dalam satu native mod LeviLauncher (Android, arm64-v8a).

## Status
Source ini **belum pernah dibuild dengan NDK maupun diuji di perangkat**. Build pertama lewat GitHub Actions.

## Build
Push ke GitHub, buka tab **Actions**, unduh artifact `DreamsGVidra` (berisi `.levipack` dan contoh DLC).

## Sebelum build: aset Anda
Source GVidra 2.8.0 tidak menyertakan video dan tekstur. Salin dari instalasi lama:

| Dari | Ke |
|---|---|
| `assets/video/loading.mp4` | `assets/video/loading.mp4` |
| `assets/video/menu/*`, `assets/image/*` | folder yang sama |
| `override/textures/` | `assets/override/textures/` |

Semua isi `assets/` ditanam ke dalam `.so`.

## Instalasi
1. Hapus mod Dreams Menu dan GVidra lama.
2. Impor `.levipack`.
3. Pasang ForceCloseOreUI (QYCottage) sebagai mod terpisah, jalankan game sekali, lalu nyalakan
   Mod Menu > GVidra > Interface > **Matikan Ore UI** dan restart.

## Cara kerja
- Dreams Menu terbuka saat layar Play muncul (JSON UI; Ore UI lewat hook rute di 1.26.71), saat keluar dari world, atau dari Mod Menu.
- Cek `logs/dreamsgvidra.log`: `state hooks: 1` berarti hook terpasang.
- Deteksi masuk/keluar world memakai hook DreamsMenuPE yang **hanya aktif di 1.26.71**
  (build id `fe42af05...`). Di versi lain hook dilewati: menu tetap jalan, tetapi animasi keluar world tidak ada.
- Loading screen memakai `assets/video/loading.mp4` bawaan dan tidak bisa diganti lewat menu.
- Render distance ditulis ke `options.txt` saat start; game bisa membatasinya sesuai perangkat.

## DLC
Zip (isi langsung di root, tanpa folder pembungkus), nama zip = id DLC. Impor lewat
Mod Menu > GVidra > DLC, pilih sebagai Active DLC, lalu restart.

| Isi | Fungsi |
|---|---|
| `dlc.json` | nama, versi, pembuat |
| `theme.json` | palet 5 warna |
| `override/ui`, `override/textures` | ubah JSON UI dan tekstur |
| `assets/video/menu`, `assets/image` | background |
| `menu/menu.js`, `menu/menu.css` | fitur baru di Dreams Menu (contoh: gacha) |
| `resource_packs`, `behavior_packs`, `skin_packs`, `world_templates` | satu folder per pack |
| `worlds/` | world baru (tidak pernah ditimpa atau dihapus) |
| `servers.txt` | `Nama|host:port` per baris |
| `native/arm64-v8a/*.so` | plugin native, ekspor `dreams_dlc_init` (lihat `src/dlc.hpp`) |

Behavior pack/addon tetap perlu diaktifkan per world. Native DLC mati secara bawaan karena
menjalankan kode apa pun di dalam game; nyalakan hanya untuk DLC yang Anda percaya.

## Lisensi
GPL-3.0 (lihat `LICENSE`, `NOTICE`). Berbasis GVidra oleh M4Lych. Berkas di `assets/override/ui`
dan `assets/layouts` diturunkan dari UI Mojang dan tetap milik Mojang.
Jangan commit JSON UI vanilla utuh (`ui_file.zip`).
