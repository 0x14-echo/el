#include "el.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define EL_SATIR_AZAMI 512
#define EL_ISTEMCI_AZAMI 32

typedef struct {
	int fd;
	char tampon[EL_SATIR_AZAMI];
	size_t uzunluk;
	int asiri_uzun;
} el_girdi_kanali;

static volatile sig_atomic_t durdur_istendi = 0;

static void sinyal_yakala(int sig)
{
	(void)sig;
	durdur_istendi = 1;
}

static void sinyalleri_kur(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = sinyal_yakala;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	sa.sa_handler = SIG_IGN;
	sigaction(SIGPIPE, &sa, NULL);
}

static void yardim_yaz(const char *prog)
{
	printf("el %s — 0x14 ekosistemi çekirdek düzeyinde girdi sürücüsü\n\n"
	       "Kullanım:\n"
	       "  %s [seçenekler]\n\n"
	       "Seçenekler:\n"
	       "  -s, --soket YOL   UNIX alan soketi dinle (varsayılan: stdin)\n"
	       "  -e, --ekran GxY   Ekran çözünürlüğünü elle ver (ör. 1920x1200)\n"
	       "  -w, --bekle MS    Başlangıçta aygıt tanıma beklemesi ms (varsayılan: 200)\n"
	       "  -v, --ayrinti     stderr üzerine ayrıntılı günlük bas\n"
	       "      --surum       Sürüm bilgisini göster\n"
	       "  -h, --yardim      Bu yardım metnini göster\n\n"
	       "Girdi Komutları (satır tabanlı):\n"
	       "  MOVE_ABS X Y      Mutlak piksel koordinatına git\n"
	       "  MOVE_REL dX dY    Bağıl piksel kaydırması\n"
	       "  BTN_DOWN L|R|M    Fare düğmesini bas\n"
	       "  BTN_UP L|R|M      Fare düğmesini bırak\n"
	       "  KEY_DOWN KOD      Donanım tarama kodunu bas (1..248)\n"
	       "  KEY_UP KOD        Donanım tarama kodunu bırak (1..248)\n",
	       EL_SURUM, prog);
}

static int ekran_coz(const char *metin, int *genislik, int *yukseklik)
{
	int g = 0, y = 0;
	char fazlalik = '\0';

	if (sscanf(metin, "%dx%d%c", &g, &y, &fazlalik) != 2 || g < 1 || y < 1) {
		return -1;
	}
	*genislik = g;
	*yukseklik = y;
	return 0;
}

static void satir_isle(el_uinput_aygit *aygit, const char *satir)
{
	el_komut komut;
	char hata[128];
	el_ayristir_sonuc r;

	r = el_satir_ayristir(satir, &komut, hata, sizeof(hata));
	if (r == EL_AYRISTIR_BOS) {
		return;
	}
	if (r == EL_AYRISTIR_HATA) {
		fprintf(stderr, "el: geçersiz komut (%s): %s\n", hata, satir);
		return;
	}
	(void)el_uinput_uygula(aygit, &komut);
}

/*
 * Kanaldan veri okur ve tamamlanan her '\n' satırını çalıştırır.
 * Dönüş: 1 devam, 0 EOF/kapandı, -1 okuma hatası.
 */
static int kanali_oku_ve_isle(el_uinput_aygit *aygit, el_girdi_kanali *kanal)
{
	char gecici[1024];
	ssize_t n;
	ssize_t i;

	for (;;) {
		n = read(kanal->fd, gecici, sizeof(gecici));
		if (n < 0) {
			if (errno == EINTR) {
				if (durdur_istendi) {
					return 0;
				}
				continue;
			}
			if (errno == EAGAIN || errno == EWOULDBLOCK) {
				return 1;
			}
			return -1;
		}
		if (n == 0) {
			if (kanal->uzunluk > 0 && !kanal->asiri_uzun) {
				kanal->tampon[kanal->uzunluk] = '\0';
				satir_isle(aygit, kanal->tampon);
			}
			kanal->uzunluk = 0;
			kanal->asiri_uzun = 0;
			return 0;
		}
		for (i = 0; i < n; i++) {
			char c = gecici[i];
			if (c == '\r') {
				continue;
			}
			if (c == '\n') {
				if (kanal->asiri_uzun) {
					fprintf(stderr,
						"el: satır %d bayt sınırını aştı, atlandı\n",
						EL_SATIR_AZAMI);
				} else {
					kanal->tampon[kanal->uzunluk] = '\0';
					satir_isle(aygit, kanal->tampon);
				}
				kanal->uzunluk = 0;
				kanal->asiri_uzun = 0;
			} else if (!kanal->asiri_uzun) {
				if (kanal->uzunluk + 1 < sizeof(kanal->tampon)) {
					kanal->tampon[kanal->uzunluk++] = c;
				} else {
					kanal->asiri_uzun = 1;
				}
			}
		}
		if ((size_t)n < sizeof(gecici)) {
			return 1;
		}
	}
}

static int stdin_dongusu(el_uinput_aygit *aygit)
{
	el_girdi_kanali kanal;
	struct pollfd pfd;

	memset(&kanal, 0, sizeof(kanal));
	kanal.fd = STDIN_FILENO;

	while (!durdur_istendi) {
		int r;

		pfd.fd = STDIN_FILENO;
		pfd.events = POLLIN;
		pfd.revents = 0;

		r = poll(&pfd, 1, -1);
		if (r < 0) {
			if (errno == EINTR) {
				continue;
			}
			fprintf(stderr, "el: stdin poll hatası (%s)\n",
				strerror(errno));
			return -1;
		}
		if (pfd.revents & (POLLIN | POLLHUP | POLLERR)) {
			int durum = kanali_oku_ve_isle(aygit, &kanal);
			if (durum <= 0) {
				break;
			}
		}
	}
	return 0;
}

static int unix_soket_ac(const char *yol)
{
	struct sockaddr_un addr;
	int fd;

	if (strlen(yol) >= sizeof(addr.sun_path)) {
		fprintf(stderr, "el: soket yolu çok uzun: %s\n", yol);
		return -1;
	}

	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
	if (fd < 0) {
		fprintf(stderr, "el: UNIX soketi oluşturulamadı (%s)\n",
			strerror(errno));
		return -1;
	}

	(void)unlink(yol);
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", yol);

	if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		fprintf(stderr, "el: soket bağlanamadı (%s): %s\n",
			yol, strerror(errno));
		close(fd);
		return -1;
	}
	if (listen(fd, 16) < 0) {
		fprintf(stderr, "el: soket dinlenemedi (%s): %s\n",
			yol, strerror(errno));
		close(fd);
		(void)unlink(yol);
		return -1;
	}
	return fd;
}

static int soket_dongusu(el_uinput_aygit *aygit, const char *soket_yolu)
{
	int sunucu_fd = unix_soket_ac(soket_yolu);
	el_girdi_kanali istemciler[EL_ISTEMCI_AZAMI];
	struct pollfd pfds[EL_ISTEMCI_AZAMI + 1];
	int i;

	if (sunucu_fd < 0) {
		return -1;
	}
	for (i = 0; i < EL_ISTEMCI_AZAMI; i++) {
		memset(&istemciler[i], 0, sizeof(istemciler[i]));
		istemciler[i].fd = -1;
	}

	if (aygit->ayrinti) {
		fprintf(stderr, "el: UNIX soketi dinleniyor: %s\n", soket_yolu);
	}

	while (!durdur_istendi) {
		int harita[EL_ISTEMCI_AZAMI + 1];
		int nfds = 0;
		int r;

		pfds[nfds].fd = sunucu_fd;
		pfds[nfds].events = POLLIN;
		pfds[nfds].revents = 0;
		harita[nfds] = -1;
		nfds++;

		for (i = 0; i < EL_ISTEMCI_AZAMI; i++) {
			if (istemciler[i].fd >= 0) {
				pfds[nfds].fd = istemciler[i].fd;
				pfds[nfds].events = POLLIN;
				pfds[nfds].revents = 0;
				harita[nfds] = i;
				nfds++;
			}
		}

		r = poll(pfds, (nfds_t)nfds, -1);
		if (r < 0) {
			if (errno == EINTR) {
				continue;
			}
			fprintf(stderr, "el: soket poll hatası (%s)\n",
				strerror(errno));
			break;
		}

		if (pfds[0].revents & POLLIN) {
			for (;;) {
				int yeni_fd = accept(sunucu_fd, NULL, NULL);
				int bos = -1;

				if (yeni_fd < 0) {
					if (errno == EAGAIN || errno == EWOULDBLOCK) {
						break;
					}
					if (errno == EINTR) {
						continue;
					}
					break;
				}
				for (i = 0; i < EL_ISTEMCI_AZAMI; i++) {
					if (istemciler[i].fd < 0) {
						bos = i;
						break;
					}
				}
				if (bos < 0) {
					close(yeni_fd);
				} else {
					memset(&istemciler[bos], 0,
					       sizeof(istemciler[bos]));
					istemciler[bos].fd = yeni_fd;
				}
			}
		}

		for (i = 1; i < nfds; i++) {
			int idx = harita[i];
			if (pfds[i].revents & (POLLIN | POLLHUP | POLLERR)) {
				int durum = kanali_oku_ve_isle(aygit,
								&istemciler[idx]);
				if (durum <= 0) {
					close(istemciler[idx].fd);
					istemciler[idx].fd = -1;
				}
			}
		}
	}

	for (i = 0; i < EL_ISTEMCI_AZAMI; i++) {
		if (istemciler[i].fd >= 0) {
			close(istemciler[i].fd);
			istemciler[i].fd = -1;
		}
	}
	close(sunucu_fd);
	(void)unlink(soket_yolu);
	return 0;
}

int main(int argc, char **argv)
{
	const char *soket_yolu = NULL;
	int ekran_g = 0, ekran_y = 0;
	unsigned int bekle_ms = 200;
	int ayrinti = 0;
	int i;
	el_uinput_aygit aygit;
	int sonuc;

	for (i = 1; i < argc; i++) {
		const char *arg = argv[i];
		if (strcmp(arg, "-h") == 0 || strcmp(arg, "--yardim") == 0) {
			yardim_yaz(argv[0]);
			return 0;
		} else if (strcmp(arg, "--surum") == 0) {
			printf("el %s\n", EL_SURUM);
			return 0;
		} else if (strcmp(arg, "-v") == 0 || strcmp(arg, "--ayrinti") == 0) {
			ayrinti = 1;
		} else if (strcmp(arg, "-s") == 0 || strcmp(arg, "--soket") == 0) {
			if (i + 1 >= argc) {
				fprintf(stderr, "el: %s için soket yolu gerekli\n",
					arg);
				return 2;
			}
			soket_yolu = argv[++i];
		} else if (strcmp(arg, "-e") == 0 || strcmp(arg, "--ekran") == 0) {
			if (i + 1 >= argc ||
			    ekran_coz(argv[i + 1], &ekran_g, &ekran_y) != 0) {
				fprintf(stderr,
					"el: geçersiz ekran boyutu (ör. 1920x1200)\n");
				return 2;
			}
			i++;
		} else if (strcmp(arg, "-w") == 0 || strcmp(arg, "--bekle") == 0) {
			char *bitis = NULL;
			long deger;
			if (i + 1 >= argc) {
				fprintf(stderr, "el: %s için milisaniye gerekli\n",
					arg);
				return 2;
			}
			errno = 0;
			deger = strtol(argv[++i], &bitis, 10);
			if (errno != 0 || bitis == argv[i] || *bitis != '\0' ||
			    deger < 0 || deger > 60000) {
				fprintf(stderr,
					"el: geçersiz bekleme süresi (0..60000 ms)\n");
				return 2;
			}
			bekle_ms = (unsigned int)deger;
		} else {
			fprintf(stderr, "el: bilinmeyen seçenek: %s\n", arg);
			return 2;
		}
	}

	if (ekran_g <= 0 || ekran_y <= 0) {
		el_ekran_boyutu_bul(&ekran_g, &ekran_y);
	}

	sinyalleri_kur();

	if (el_uinput_ac(&aygit, ekran_g, ekran_y, bekle_ms, ayrinti) != 0) {
		return 1;
	}

	if (soket_yolu != NULL) {
		sonuc = soket_dongusu(&aygit, soket_yolu);
	} else {
		sonuc = stdin_dongusu(&aygit);
	}

	el_uinput_kapat(&aygit);
	return (sonuc == 0) ? 0 : 1;
}
