# el

**0x14 ekosistemi için yaratılmış, sıfır bağımlılıklı, Linux çekirdeği `/dev/uinput` tabanlı sürtünmesiz fare ve klavye sürücüsü.**

`el`, X11 veya Wayland pencere yöneticisi protokollerine (XTest, `xdotool`, `wtype` vb.) dokunmadan doğrudan Linux çekirdeğinin `/dev/uinput` arayüzü üzerinden sisteme fiziksel birer **Sanal USB Klavye ve Fare** kaydeder. Bu sayede kilit ekranında, root yetkili pencerelerde, Wayland bileştiricilerinde, tam ekran oyunlarda veya odak kaybı yaşanan durumlarda pencere sistemi engellerine takılmadan donanım düzeyinde girdi üretebilir.

## Tasarım İlkesi (KISS)

`el`, [KISS (Keep It Simple, Stupid)](https://ixdf.org/literature/article/kiss-keep-it-simple-stupid-a-design-principle) ilkesi merkeze alınarak tasarlanmıştır:

- **Sıfır harici kütüphane:** Yalnızca standart C11 kitaplığı ve Linux çekirdek başlıkları (`<linux/uinput.h>`, `<linux/input.h>`) kullanılır.
- **Üç temiz sanal USB aygıtı:** `libinput` / `udev` sınıflandırma çakışmalarını önlemek için mutlak eksen, bağıl eksen ve klavye yetenekleri tek bir karma aygıta yığılmaz; `el-klavye`, `el-fare-bagil` ve `el-fare-mutlak` olarak üç ayrı sanal USB aygıtı açılır.
- **Takılı tuş koruması:** Basılı bırakılan tüm klavye tuşları ve fare düğmeleri izlenir; program normal kapandığında veya `SIGINT`/`SIGTERM` aldığında tüm basılı tuş/düğmeler çekirdeğe bırakma olayı olarak gönderilmeden çıkış yapılmaz.
- **Tekrarlı mutlak koordinat koruması:** Çekirdek `evdev` katmanı ardışık aynı `ABS_X`/`ABS_Y` değerlerini süzdüğünden, fiziksel fare arada imleci kaydırmış olsa bile aynı koordinata yeniden gidilebilmesi için 1 piksellik mikro düzeltme ile hedef koordinat kesinleştirilir.
- **Boşta %0 CPU:** Hem `stdin` hem de UNIX alan soketi döngüsü `poll()` üzerinde uyur; veri gelmedikçe işlemci tüketmez.

## Mimari

- **`src/el.h`**: Ortak protokol veri tipleri, aygıt durumu ve işlev sözleşmeleri.
- **`src/el_proto.c`**: Satır tabanlı komut ayrıştırıcı (`MOVE_ABS`, `MOVE_REL`, `BTN_DOWN`, `BTN_UP`, `KEY_DOWN`, `KEY_UP`), yorum (`#`) ve sınır denetimi.
- **`src/el_uinput.c`**: `/dev/uinput` sanal USB aygıt yaşam döngüsü, `/sys/class/graphics/fb0` ve `/sys/class/drm` üzerinden çekirdek ekran çözünürlüğü tespiti, olay yazımı ve temiz kapanış.
- **`src/main.c`**: Komut satırı ayrıştırıcısı, sinyal yönetimi ve `stdin` / UNIX alan soketi (`-s`) olay döngüsü.
- **`tests/test_proto.c`**: Protokol ayrıştırıcısı için ASan + UBSan destekli birim testleri.

## Derleme

```sh
make        # ./el tek çalıştırılabilir ikili dosyasını üretir
make asan   # ./el-asan (AddressSanitizer + UndefinedBehaviorSanitizer)
make test   # Protokol birim testlerini çalıştırır
```

## Kullanım

```text
el [seçenekler]
  -s, --soket YOL   UNIX alan soketi dinle (varsayılan: stdin)
  -e, --ekran GxY   Ekran çözünürlüğünü elle ver (ör. 1920x1200)
  -w, --bekle MS    Başlangıçta aygıt tanıma beklemesi ms (varsayılan: 200)
  -v, --ayrinti     stderr üzerine ayrıntılı günlük bas
      --surum       Sürüm bilgisini göster
  -h, --yardim      Bu yardım metnini göster
```

### Protokol Komutları

Her satır tek bir komut içerir; boş satırlar ve `#` ile başlayan satırlar yoksayılır.

| Komut | Açıklama | Örnek |
| --- | --- | --- |
| `MOVE_ABS X Y` | Mutlak piksel koordinatına donanım seviyesinde git | `MOVE_ABS 960 540` |
| `MOVE_REL dX dY` | Bağıl donanım piksel kaydırması yap | `MOVE_REL 50 -25` |
| `BTN_DOWN L\|R\|M` | Donanım fare düğmesini bas (Sol / Sağ / Orta) | `BTN_DOWN L` |
| `BTN_UP L\|R\|M` | Donanım fare düğmesini bırak | `BTN_UP L` |
| `KEY_DOWN KOD` | Linux evdev donanım tarama kodunu bas (`1..248`, onluk veya `0x`) | `KEY_DOWN 30` |
| `KEY_UP KOD` | Linux evdev donanım tarama kodunu bırak (`1..248`) | `KEY_UP 30` |

### Örnekler

```sh
# Standart girdi üzerinden tek seferlik mutlak + bağıl hareket
printf "MOVE_ABS 400 300\nMOVE_REL 50 -25\n" | ./el

# UNIX alan soketi üzerinden sürekli servis olarak çalıştır
./el -s /tmp/el.sock -v

# Başka bir süreçten sokete komut gönder (ör. socat veya nc -U ile)
printf "MOVE_ABS 960 540\nBTN_DOWN L\nBTN_UP L\n" | nc -U /tmp/el.sock
```

### `/dev/uinput` İzinleri

`el` çalıştıracak kullanıcının `/dev/uinput` üzerinde okuma/yazma yetkisi olmalıdır (udev kuralı ile `uinput` veya kullanıcı ACL'i tanımlanabilir).

## Yapılacaklar (TODO)

- [ ] **Windows arka ucu ve diğer işletim sistemleri:** Mevcut sürüm yalnızca Linux `/dev/uinput` hedefler. İleride Windows için düşük seviyeli tarama kodu tabanlı `SendInput` (LL-Hook aşaması) ve diğer işletim sistemleri destekleri eklenecektir.
- [ ] **Zig ve ASM geçişi:** Çekirdek mimari ileride **Zig** ile yeniden yazılacak, gecikmeye duyarlı kritik noktalar ise doğrudan **ASM** ile yazılacaktır.

## Lisans

Bu yazılım **uac lisansı (0x14 Ekosistemi)** ile lisanslanmıştır. Ayrıntılar için [LICENSE](LICENSE) dosyasına bakın.
