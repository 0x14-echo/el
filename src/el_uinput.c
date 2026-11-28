#include "el.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define EL_SATICI_ID 0x0014
#define EL_SURUM_ID  0x0001

void el_uyku_ms(unsigned int ms)
{
	struct timespec ts;

	if (ms == 0) {
		return;
	}
	ts.tv_sec = (time_t)(ms / 1000U);
	ts.tv_nsec = (long)((ms % 1000U) * 1000000L);
	nanosleep(&ts, NULL);
}

static int tam_yaz(int fd, const void *veri, size_t uzunluk)
{
	const unsigned char *p = (const unsigned char *)veri;
	size_t kalan = uzunluk;

	while (kalan > 0) {
		ssize_t yazilan = write(fd, p, kalan);
		if (yazilan < 0) {
			if (errno == EINTR) {
				continue;
			}
			return -1;
		}
		p += yazilan;
		kalan -= (size_t)yazilan;
	}
	return 0;
}

static int olay_gonder(int fd, uint16_t tip, uint16_t kod, int32_t deger)
{
	struct input_event ev;

	memset(&ev, 0, sizeof(ev));
	ev.type = tip;
	ev.code = kod;
	ev.value = deger;
	return tam_yaz(fd, &ev, sizeof(ev));
}

static int senkron_gonder(int fd)
{
	return olay_gonder(fd, EV_SYN, SYN_REPORT, 0);
}

static int fb0_boyut_oku(int *genislik, int *yukseklik)
{
	FILE *f = fopen("/sys/class/graphics/fb0/virtual_size", "r");
	int g = 0, y = 0;

	if (f == NULL) {
		return -1;
	}
	if (fscanf(f, "%d,%d", &g, &y) == 2 && g > 0 && y > 0) {
		fclose(f);
		*genislik = g;
		*yukseklik = y;
		return 0;
	}
	fclose(f);
	return -1;
}

static int drm_boyut_oku(int *genislik, int *yukseklik)
{
	DIR *d = opendir("/sys/class/drm");
	struct dirent *girdi;

	if (d == NULL) {
		return -1;
	}
	while ((girdi = readdir(d)) != NULL) {
		char yol[512];
		char durum[32];
		FILE *f;
		int g = 0, y = 0;

		if (strncmp(girdi->d_name, "card", 4) != 0 ||
		    strchr(girdi->d_name, '-') == NULL) {
			continue;
		}
		snprintf(yol, sizeof(yol), "/sys/class/drm/%s/status", girdi->d_name);
		f = fopen(yol, "r");
		if (f == NULL) {
			continue;
		}
		if (fgets(durum, sizeof(durum), f) == NULL) {
			fclose(f);
			continue;
		}
		fclose(f);
		if (strncmp(durum, "connected", 9) != 0) {
			continue;
		}
		snprintf(yol, sizeof(yol), "/sys/class/drm/%s/modes", girdi->d_name);
		f = fopen(yol, "r");
		if (f == NULL) {
			continue;
		}
		if (fscanf(f, "%dx%d", &g, &y) == 2 && g > 0 && y > 0) {
			fclose(f);
			closedir(d);
			*genislik = g;
			*yukseklik = y;
			return 0;
		}
		fclose(f);
	}
	closedir(d);
	return -1;
}

void el_ekran_boyutu_bul(int *genislik, int *yukseklik)
{
	if (fb0_boyut_oku(genislik, yukseklik) == 0) {
		return;
	}
	if (drm_boyut_oku(genislik, yukseklik) == 0) {
		return;
	}
	*genislik = 1920;
	*yukseklik = 1200;
}

static int uinput_fd_ac(void)
{
	int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (fd < 0) {
		fprintf(stderr, "el: /dev/uinput açılamadı (%s)\n", strerror(errno));
		return -1;
	}
	return fd;
}

static int aygit_kur_ve_olustur(int fd, const char *ad, uint16_t urun_id)
{
	struct uinput_setup kurulum;

	memset(&kurulum, 0, sizeof(kurulum));
	kurulum.id.bustype = BUS_USB;
	kurulum.id.vendor = EL_SATICI_ID;
	kurulum.id.product = urun_id;
	kurulum.id.version = EL_SURUM_ID;
	snprintf(kurulum.name, UINPUT_MAX_NAME_SIZE, "%s", ad);

	if (ioctl(fd, UI_DEV_SETUP, &kurulum) < 0) {
		fprintf(stderr, "el: %s için UI_DEV_SETUP başarısız (%s)\n",
			ad, strerror(errno));
		return -1;
	}
	if (ioctl(fd, UI_DEV_CREATE) < 0) {
		fprintf(stderr, "el: %s için UI_DEV_CREATE başarısız (%s)\n",
			ad, strerror(errno));
		return -1;
	}
	return 0;
}

static int klavye_olustur(void)
{
	int fd = uinput_fd_ac();
	int kod;

	if (fd < 0) {
		return -1;
	}
	if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0) {
		fprintf(stderr, "el: klavye EV_KEY ayarlanamadı (%s)\n",
			strerror(errno));
		close(fd);
		return -1;
	}
	for (kod = EL_TUS_EN_AZ; kod <= EL_TUS_EN_FAZLA; kod++) {
		if (ioctl(fd, UI_SET_KEYBIT, kod) < 0) {
			fprintf(stderr, "el: klavye tuş biti (%d) ayarlanamadı (%s)\n",
				kod, strerror(errno));
			close(fd);
			return -1;
		}
	}
	if (aygit_kur_ve_olustur(fd, "el-klavye", 0x0001) != 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static int bagil_fare_olustur(void)
{
	int fd = uinput_fd_ac();

	if (fd < 0) {
		return -1;
	}
	if (ioctl(fd, UI_SET_EVBIT, EV_REL) < 0 ||
	    ioctl(fd, UI_SET_RELBIT, REL_X) < 0 ||
	    ioctl(fd, UI_SET_RELBIT, REL_Y) < 0 ||
	    ioctl(fd, UI_SET_RELBIT, REL_WHEEL) < 0 ||
	    ioctl(fd, UI_SET_RELBIT, REL_HWHEEL) < 0 ||
	    ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_LEFT) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_RIGHT) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_MIDDLE) < 0) {
		fprintf(stderr, "el: bağıl fare yetenekleri ayarlanamadı (%s)\n",
			strerror(errno));
		close(fd);
		return -1;
	}
	if (aygit_kur_ve_olustur(fd, "el-fare-bagil", 0x0002) != 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static int mutlak_fare_olustur(int genislik, int yukseklik)
{
	int fd = uinput_fd_ac();
	struct uinput_abs_setup abs_x;
	struct uinput_abs_setup abs_y;

	if (fd < 0) {
		return -1;
	}
	if (ioctl(fd, UI_SET_EVBIT, EV_ABS) < 0 ||
	    ioctl(fd, UI_SET_ABSBIT, ABS_X) < 0 ||
	    ioctl(fd, UI_SET_ABSBIT, ABS_Y) < 0 ||
	    ioctl(fd, UI_SET_PROPBIT, INPUT_PROP_DIRECT) < 0 ||
	    ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_LEFT) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_RIGHT) < 0 ||
	    ioctl(fd, UI_SET_KEYBIT, BTN_MIDDLE) < 0) {
		fprintf(stderr, "el: mutlak fare yetenekleri ayarlanamadı (%s)\n",
			strerror(errno));
		close(fd);
		return -1;
	}

	memset(&abs_x, 0, sizeof(abs_x));
	abs_x.code = ABS_X;
	abs_x.absinfo.minimum = 0;
	abs_x.absinfo.maximum = genislik - 1;
	abs_x.absinfo.resolution = 1;

	memset(&abs_y, 0, sizeof(abs_y));
	abs_y.code = ABS_Y;
	abs_y.absinfo.minimum = 0;
	abs_y.absinfo.maximum = yukseklik - 1;
	abs_y.absinfo.resolution = 1;

	if (ioctl(fd, UI_ABS_SETUP, &abs_x) < 0 ||
	    ioctl(fd, UI_ABS_SETUP, &abs_y) < 0) {
		fprintf(stderr, "el: mutlak eksen sınırları ayarlanamadı (%s)\n",
			strerror(errno));
		close(fd);
		return -1;
	}
	if (aygit_kur_ve_olustur(fd, "el-fare-mutlak", 0x0003) != 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static uint16_t buton_kodu(el_buton b)
{
	switch (b) {
	case EL_BTN_SOL:
		return BTN_LEFT;
	case EL_BTN_SAG:
		return BTN_RIGHT;
	case EL_BTN_ORTA:
		return BTN_MIDDLE;
	}
	return BTN_LEFT;
}

int el_uinput_ac(el_uinput_aygit *aygit, int genislik, int yukseklik,
		 unsigned int bekle_ms, int ayrinti)
{
	if (aygit == NULL || genislik < 1 || yukseklik < 1) {
		return -1;
	}

	memset(aygit, 0, sizeof(*aygit));
	aygit->fd_klavye = -1;
	aygit->fd_fare_bagil = -1;
	aygit->fd_fare_mutlak = -1;
	aygit->ekran_genislik = genislik;
	aygit->ekran_yukseklik = yukseklik;
	aygit->imlec_x = genislik / 2;
	aygit->imlec_y = yukseklik / 2;
	aygit->ayrinti = ayrinti;

	aygit->fd_klavye = klavye_olustur();
	if (aygit->fd_klavye < 0) {
		el_uinput_kapat(aygit);
		return -1;
	}

	aygit->fd_fare_bagil = bagil_fare_olustur();
	if (aygit->fd_fare_bagil < 0) {
		el_uinput_kapat(aygit);
		return -1;
	}

	aygit->fd_fare_mutlak = mutlak_fare_olustur(genislik, yukseklik);
	if (aygit->fd_fare_mutlak < 0) {
		el_uinput_kapat(aygit);
		return -1;
	}

	/* udev ve libinput'un yeni sanal USB aygıtları bağlaması için kısa bekleme */
	el_uyku_ms(bekle_ms);

	if (aygit->ayrinti) {
		fprintf(stderr,
			"el: /dev/uinput aygıtları hazır (ekran=%dx%d, bekleme=%u ms)\n",
			genislik, yukseklik, bekle_ms);
	}
	return 0;
}

static int sinirla(int deger, int en_az, int en_fazla)
{
	if (deger < en_az) {
		return en_az;
	}
	if (deger > en_fazla) {
		return en_fazla;
	}
	return deger;
}

static int mutlak_git(el_uinput_aygit *aygit, int hedef_x, int hedef_y)
{
	int x = sinirla(hedef_x, 0, aygit->ekran_genislik - 1);
	int y = sinirla(hedef_y, 0, aygit->ekran_yukseklik - 1);

	/*
	 * Çekirdek evdev aynı ABS_X/ABS_Y değerini tekrar gönderildiğinde süzer.
	 * Fiziksel fare arada imleci kaydırmış olabileceğinden, aynı koordinat
	 * istendiğinde 1 piksel dürtüp hemen hedefe dönüyoruz.
	 */
	if (aygit->mutlak_ilklendi &&
	    aygit->son_mutlak_x == x && aygit->son_mutlak_y == y) {
		int durt_x = x;
		int durt_y = y;

		if (aygit->ekran_genislik > 1) {
			durt_x = (x > 0) ? (x - 1) : (x + 1);
		} else if (aygit->ekran_yukseklik > 1) {
			durt_y = (y > 0) ? (y - 1) : (y + 1);
		}
		if (olay_gonder(aygit->fd_fare_mutlak, EV_ABS, ABS_X, durt_x) != 0 ||
		    olay_gonder(aygit->fd_fare_mutlak, EV_ABS, ABS_Y, durt_y) != 0 ||
		    senkron_gonder(aygit->fd_fare_mutlak) != 0) {
			return -1;
		}
	}

	if (olay_gonder(aygit->fd_fare_mutlak, EV_ABS, ABS_X, x) != 0 ||
	    olay_gonder(aygit->fd_fare_mutlak, EV_ABS, ABS_Y, y) != 0 ||
	    senkron_gonder(aygit->fd_fare_mutlak) != 0) {
		return -1;
	}

	aygit->imlec_x = x;
	aygit->imlec_y = y;
	aygit->son_mutlak_x = x;
	aygit->son_mutlak_y = y;
	aygit->mutlak_ilklendi = 1;
	return 0;
}

int el_uinput_uygula(el_uinput_aygit *aygit, const el_komut *komut)
{
	int r = 0;

	if (aygit == NULL || komut == NULL) {
		return -1;
	}

	switch (komut->tur) {
	case EL_KMT_BOS:
		return 0;

	case EL_KMT_MOVE_ABS:
		r = mutlak_git(aygit, komut->a, komut->b);
		break;

	case EL_KMT_MOVE_REL: {
		int bas_x = aygit->imlec_x;
		int bas_y = aygit->imlec_y;
		int uyg_dx = 0;
		int uyg_dy = 0;
		int kalan_x;
		int kalan_y;
		int ara_x;
		int ara_y;

		(void)el_bagil_sinir_hesapla(&aygit->imlec_x, &aygit->imlec_y,
					     aygit->ekran_genislik,
					     aygit->ekran_yukseklik,
					     komut->a, komut->b,
					     &uyg_dx, &uyg_dy);
		if (uyg_dx == 0 && uyg_dy == 0) {
			return 0;
		}
		kalan_x = uyg_dx;
		kalan_y = uyg_dy;
		ara_x = bas_x;
		ara_y = bas_y;
		while (kalan_x != 0 || kalan_y != 0) {
			int parca_x = sinirla(kalan_x, -EL_YUMUSAK_ADIM_AZAMI,
					      EL_YUMUSAK_ADIM_AZAMI);
			int parca_y = sinirla(kalan_y, -EL_YUMUSAK_ADIM_AZAMI,
					      EL_YUMUSAK_ADIM_AZAMI);
			ara_x += parca_x;
			ara_y += parca_y;
			if (aygit->mutlak_ilklendi) {
				/*
				 * MOVE_ABS ile senkron kurulduysa X11/libinput ivmelenme
				 * kaymasını önlemek için adımları mutlak eksenden uygula.
				 */
				r = mutlak_git(aygit, ara_x, ara_y);
			} else {
				if (parca_x != 0) {
					r = olay_gonder(aygit->fd_fare_bagil, EV_REL,
							REL_X, parca_x);
				}
				if (r == 0 && parca_y != 0) {
					r = olay_gonder(aygit->fd_fare_bagil, EV_REL,
							REL_Y, parca_y);
				}
				if (r == 0) {
					r = senkron_gonder(aygit->fd_fare_bagil);
				}
			}
			if (r != 0) {
				break;
			}
			kalan_x -= parca_x;
			kalan_y -= parca_y;
		}
		break;
	}

	case EL_KMT_BTN_DOWN:
	case EL_KMT_BTN_UP: {
		int basili = (komut->tur == EL_KMT_BTN_DOWN) ? 1 : 0;
		uint16_t kod = buton_kodu(komut->buton);
		r = olay_gonder(aygit->fd_fare_bagil, EV_KEY, kod, basili);
		if (r == 0) {
			r = senkron_gonder(aygit->fd_fare_bagil);
		}
		if (r == 0) {
			aygit->basili_buton[komut->buton] = (uint8_t)basili;
		}
		break;
	}

	case EL_KMT_KEY_DOWN:
	case EL_KMT_KEY_UP: {
		int basili = (komut->tur == EL_KMT_KEY_DOWN) ? 1 : 0;
		uint16_t kod = (uint16_t)komut->a;
		r = olay_gonder(aygit->fd_klavye, EV_KEY, kod, basili);
		if (r == 0) {
			r = senkron_gonder(aygit->fd_klavye);
		}
		if (r == 0) {
			aygit->basili_tus[kod] = (uint8_t)basili;
		}
		break;
	}
	}

	if (r != 0) {
		fprintf(stderr, "el: çekirdeğe olay yazılamadı (%s)\n",
			strerror(errno));
		return -1;
	}

	aygit->olay_sayisi++;
	return 0;
}

static void tek_aygit_yok_et(int *fd)
{
	if (*fd >= 0) {
		(void)ioctl(*fd, UI_DEV_DESTROY);
		close(*fd);
		*fd = -1;
	}
}

void el_uinput_kapat(el_uinput_aygit *aygit)
{
	int i;
	int birakildi = 0;

	if (aygit == NULL) {
		return;
	}

	if (aygit->fd_fare_bagil >= 0) {
		for (i = 0; i < 3; i++) {
			if (aygit->basili_buton[i]) {
				(void)olay_gonder(aygit->fd_fare_bagil, EV_KEY,
						  buton_kodu((el_buton)i), 0);
				aygit->basili_buton[i] = 0;
				birakildi = 1;
			}
		}
		if (birakildi) {
			(void)senkron_gonder(aygit->fd_fare_bagil);
		}
	}

	if (aygit->fd_klavye >= 0) {
		int tus_birakildi = 0;
		for (i = EL_TUS_EN_AZ; i <= EL_TUS_EN_FAZLA; i++) {
			if (aygit->basili_tus[i]) {
				(void)olay_gonder(aygit->fd_klavye, EV_KEY,
						  (uint16_t)i, 0);
				aygit->basili_tus[i] = 0;
				tus_birakildi = 1;
			}
		}
		if (tus_birakildi) {
			(void)senkron_gonder(aygit->fd_klavye);
		}
	}

	/* Tek seferlik boru hattı komutlarının kullanıcı alanına yetişmesi için */
	if (aygit->olay_sayisi > 0) {
		el_uyku_ms(25);
	}

	tek_aygit_yok_et(&aygit->fd_fare_mutlak);
	tek_aygit_yok_et(&aygit->fd_fare_bagil);
	tek_aygit_yok_et(&aygit->fd_klavye);
}
