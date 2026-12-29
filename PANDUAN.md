# Panduan GebraVidra 3.9.0-beta

## Pembaruan 3.9.0-beta

### Navigasi kamera menu HTML
- Seret satu jari / tombol kiri mouse untuk memutar sudut pandang.
- Cubit dua jari atau gunakan roda mouse untuk zoom in/out.
- Geser dua jari atau seret tombol kanan mouse untuk memindahkan kamera.
- Gunakan tombol `+`, `−`, dan `◎` di kanan bawah untuk zoom dan reset.
- Kontrol berlaku pada Worlds, Servers, dan Realms; zoom juga berlaku saat sebuah objek dipilih.

### Performa dan visual
- Render berjalan mengikuti refresh display; tidak ada limiter 22 ms yang sebelumnya menurunkan 60 Hz ke sekitar 30 FPS.
- Resolusi render WebGL dibatasi untuk menekan beban GPU pada Android.
- Mesh planet dan galaksi dibuat bertahap, dan mesh planet sekelas dipakai bersama untuk menghindari duplikasi.
- Orbit diperlebar, jarak kamera overview dihitung dari radius sistem, serta ditambah variasi planet, cincin, sabuk asteroid/Kuiper, dan bulan.
- Tampilan galaksi server mendapat inti lebih terang dan lengan spiral yang lebih padat.

### Daftar server
- GebraVidra membaca `minecraftpe/external_servers.txt` dari profil `_shared`, profil versi yang terisolasi, dan lokasi legacy LeviLauncher yang masih dapat diakses.
- Daftar server Google Play Minecraft dibaca sebagai sumber tambahan saja; dunia dari instalasi itu tidak dicampur ke daftar world aktif LeviLauncher.
- Server unik disatukan berdasarkan alamat dan port. Format timestamp serta alamat IPv6 ditangani saat parsing.
- Saat tab Servers dibuka, log juga mencatat jumlah server yang lolos validasi HTML. Jika jumlahnya bukan 31, periksa `Download/GVidra/logs/gvidra.log` untuk baris `dreams: read ... saved server rows`, `server list not found`, `cannot open server list`, dan `saved servers passed HTML validation`. Tidak ada akses langsung ke database privat launcher di luar file yang dapat dibaca proses game.

### Alur layar dan attribution
- Tombol `Close` menyembunyikan HTML, lalu mengirim satu tombol Back setelah jeda singkat agar layar Play vanilla tertutup dan kembali ke Start Screen.
- Setelah keluar dari world, menu HTML menggunakan kembali WebView yang sudah siap jika Activity game tidak berubah.
- `CHANGELOG.md` dan `UPDATE_PROVENANCE.md` mencatat model AI, versi, tanggal, serta ID update `GV-20261229-390B-CHATGPT-GPT6-01`. Identitas akun ChatGPT tidak tersedia bagi source project; karena itu yang dicatat adalah model dan ID update, bukan akun.

### Batas validasi
JavaScript syntax, file JSON, shell scripts, dan ZIP dapat diperiksa dari source. Build native Android, pengujian WebGL pada GPU HP, serta verifikasi bahwa seluruh entri server terbaca wajib diuji di perangkat dan instance LeviLauncher yang digunakan.

---

# Panduan perubahan GVidra 3.3.0

Status: **belum di-compile penuh dan belum dicoba di HP.** `splash.cpp` dan `marker.cpp`
hanya dicek sintaksnya dengan header Android tiruan, dan `scene.hpp` dicompile di komputer.
`assets.cpp`, `dreams.cpp`, `intro.cpp`, `render.cpp` baru dibaca ulang saja.
Build pertama di GitHub adalah tes sebenarnya.

## 1. Apa yang berubah

**Loading screen.** Bagian pertama animasi pembuka (latar biru, huruf GVIDRA) diganti
videomu selama 5 detik, 2560x1440, dengan suara. Setelah itu jendela terbuka ke gua,
judul, dan loading bar seperti semula. Teks "BY M4LYCH" dipindah ke bagian bawah.
Video utuh tidak dipotong; sisa layar yang lebih lebar diisi warna tepi videonya.
Kalau HP gagal memutar video, animasi lama yang tampil.

**Video tertanam di `libGVidra.so`.** Tidak ada file video di folder mod yang bisa ditukar.

**Tombol Create New di menu solar system.** "+ New World" dan "Create New World" (matahari)
menutup menu, lalu mod menekan sendiri tombol asli `create_new_world_button` milik game.
Jadi `$pressed_button_name` (`button.menu_local_world_create` atau
`button.new_world_upload`) tetap diatur oleh game. Tombol JSON UI tidak bisa dipanggil
langsung dari kode, makanya caranya lewat sentuhan otomatis. `play_screen` bisa
terlihat sekejap. Kalau tombol tidak ketemu, muncul pesan "Tap Create New".

## 2. File yang diubah

| File | Perubahan |
|---|---|
| `assets/splash.mp4` | baru, videomu |
| `src/splash.cpp`, `splash.hpp` | baru, menanam, memutar, dan menggambar video |
| `src/intro.cpp` | urutan: video, jendela, gua |
| `src/scene.hpp` | `intro()` dipecah jadi `rim()` dan `front()` |
| `src/render.cpp` | reset video saat konteks GL dibuat ulang |
| `src/assets.cpp` | `markCreate()`: titik warna 4x4 di dekat tombol Create |
| `src/marker.cpp`, `marker.hpp` | mencari titik itu di layar |
| `src/dreams.cpp` | perintah `tap:create`, fungsi `press()` dan `tapThread()` |
| `src/dreams_html.hpp` | tombol mengirim `tap:create` |
| `src/mod.cpp` | versi, `stopSplash()` |
| `CMakeLists.txt` | `splash.cpp`, path video, library `aaudio` |
| `manifest.json`, `CHANGELOG.md` | versi 3.3.0 |

Untuk melihat baris per baris, buka `perubahan.diff`.

## 3. Mengedit sendiri

| Ingin | Ubah |
|---|---|
| Ganti video | timpa `assets/splash.mp4` (H.264 + AAC). Kalau ukurannya bukan 2560x1440, ubah angka di `startSplash()` |
| Lama video (misal hanya huruf jatuh, sekitar 2.2 detik) | `kVideoSeconds` di `src/intro.cpp`, contoh `2.2f` |
| Matikan suara | `kSound = false` di `src/splash.cpp` |
| Lama transisi jendela | `kWindowSeconds` di `src/intro.cpp` |
| Teks Discord atau kredit | `front()` di `src/scene.hpp` |
| Titik sentuh meleset | angka `14 * unit` di `searchCreate()`, `src/marker.cpp` |

Setiap perubahan, termasuk ganti video, harus di-build ulang.

## 4. Build dari HP (GitHub Codespaces)

1. Buat repo baru di GitHub (centang "Add a README").
2. Tombol **Code > Codespaces > Create codespace**.
3. Upload `GVidra-source-3_3_0.zip` ke daftar file (tekan lama > Upload).
4. Di terminal jalankan:

```sh
unzip -o GVidra-source-3_3_0.zip && rm GVidra-source-3_3_0.zip
chmod +x tools/*.sh
git add -A && git commit -m "GVidra 3.3.0" && git push
```

5. Buka tab **Actions**, tunggu build hijau, unduh **GVidra-levipack** di Artifacts.
6. Ekstrak zip itu, lalu import `.levipack` di LeviLauncher.

Kalau build merah, salin baris yang berisi `error:` dan kirim ke saya.

Paket ini tidak ditandatangani kecuali kamu punya private key dan menyimpannya
sebagai secret `GVIDRA_SIGNING_KEY`.

## 5. Tes dan cek log

Log: `Download/GVidra/logs/gvidra.log`

| Baris log | Artinya |
|---|---|
| `splash: video decoder unavailable` | HP tidak bisa decode videonya |
| `splash: no picture` | video terlambat, animasi lama dipakai |
| `create button marked: 0` | nama tombol di versi MCBE-mu berbeda |
| `create button at X,Y` | tombol ketemu dan akan ditekan |
| `create button not found on screen` | tombol tidak terlihat (tab lain atau Ore UI) |
| `dreams: the tap was refused` | Android menolak sentuhan otomatis |

- Layar pembuat dunia butuh ForceCloseOreUI, sama seperti sebelumnya.
- Kalau game macet saat loading, sebagian video bisa terlewat karena videonya
  mengikuti waktu nyata.

## 6. Batasan

- Menanam video mencegah orang menukar file di folder. Orang yang membongkar `.so`
  atau build ulang dari source tetap bisa menggantinya.
- GVidra berlisensi GPL-3.0: kalau `.levipack` hasil ubahan dibagikan, source-nya juga
  harus tersedia, `LICENSE`/`NOTICE` tetap ada, M4Lych tetap dikreditkan, dan tandai
  bahwa itu versi modifikasi.
