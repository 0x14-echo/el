#include "el.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void hata_yaz(char *tampon, unsigned long boyut, const char *mesaj)
{
	if (tampon != NULL && boyut > 0) {
		snprintf(tampon, boyut, "%s", mesaj);
	}
}

static const char *bosluk_atla(const char *p)
{
	while (*p != '\0' && isspace((unsigned char)*p)) {
		p++;
	}
	return p;
}

static int sonraki_sozcuk(const char **imlec, char *cikti, unsigned long boyut)
{
	const char *p = bosluk_atla(*imlec);
	unsigned long i = 0;

	if (*p == '\0') {
		return 0;
	}
	while (*p != '\0' && !isspace((unsigned char)*p)) {
		if (i + 1 >= boyut) {
			return -1;
		}
		cikti[i++] = *p++;
	}
	cikti[i] = '\0';
	*imlec = p;
	return 1;
}

static int tam_sayi_coz(const char *metin, int taban, int *sonuc)
{
	char *bitis = NULL;
	long deger;

	if (metin == NULL || *metin == '\0') {
		return -1;
	}
	errno = 0;
	deger = strtol(metin, &bitis, taban);
	if (errno == ERANGE || bitis == metin || *bitis != '\0') {
		return -1;
	}
	if (deger < INT_MIN || deger > INT_MAX) {
		return -1;
	}
	*sonuc = (int)deger;
	return 0;
}

static int buton_coz(const char *metin, el_buton *cikti)
{
	if (metin == NULL || metin[0] == '\0' || metin[1] != '\0') {
		return -1;
	}
	switch (metin[0]) {
	case 'L':
		*cikti = EL_BTN_SOL;
		return 0;
	case 'R':
		*cikti = EL_BTN_SAG;
		return 0;
	case 'M':
		*cikti = EL_BTN_ORTA;
		return 0;
	default:
		return -1;
	}
}

el_ayristir_sonuc el_satir_ayristir(const char *satir, el_komut *cikti,
				    char *hata_tamponu, unsigned long hata_boyut)
{
	char belirtec[64];
	char arg1[64];
	char arg2[64];
	char fazlalik[16];
	const char *imlec;
	int r;

	if (satir == NULL || cikti == NULL) {
		hata_yaz(hata_tamponu, hata_boyut, "Geçersiz dahili parametre");
		return EL_AYRISTIR_HATA;
	}

	memset(cikti, 0, sizeof(*cikti));
	imlec = bosluk_atla(satir);
	if (*imlec == '\0' || *imlec == '#') {
		cikti->tur = EL_KMT_BOS;
		return EL_AYRISTIR_BOS;
	}

	r = sonraki_sozcuk(&imlec, belirtec, sizeof(belirtec));
	if (r < 0) {
		hata_yaz(hata_tamponu, hata_boyut, "Komut adı çok uzun");
		return EL_AYRISTIR_HATA;
	}
	if (r == 0) {
		cikti->tur = EL_KMT_BOS;
		return EL_AYRISTIR_BOS;
	}

	if (strcmp(belirtec, "MOVE_ABS") == 0 || strcmp(belirtec, "MOVE_REL") == 0) {
		int is_abs = (strcmp(belirtec, "MOVE_ABS") == 0);
		if (sonraki_sozcuk(&imlec, arg1, sizeof(arg1)) <= 0 ||
		    sonraki_sozcuk(&imlec, arg2, sizeof(arg2)) <= 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Eksik koordinat: iki tam sayı bekleniyor");
			return EL_AYRISTIR_HATA;
		}
		if (sonraki_sozcuk(&imlec, fazlalik, sizeof(fazlalik)) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Fazla parametre: yalnızca iki sayı bekleniyor");
			return EL_AYRISTIR_HATA;
		}
		if (tam_sayi_coz(arg1, 10, &cikti->a) != 0 ||
		    tam_sayi_coz(arg2, 10, &cikti->b) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Geçersiz koordinat sayısı");
			return EL_AYRISTIR_HATA;
		}
		cikti->tur = is_abs ? EL_KMT_MOVE_ABS : EL_KMT_MOVE_REL;
		return EL_AYRISTIR_TAMAM;
	}

	if (strcmp(belirtec, "BTN_DOWN") == 0 || strcmp(belirtec, "BTN_UP") == 0) {
		int is_down = (strcmp(belirtec, "BTN_DOWN") == 0);
		if (sonraki_sozcuk(&imlec, arg1, sizeof(arg1)) <= 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Eksik düğme parametresi: L, R veya M bekleniyor");
			return EL_AYRISTIR_HATA;
		}
		if (sonraki_sozcuk(&imlec, fazlalik, sizeof(fazlalik)) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Fazla parametre: yalnızca L, R veya M bekleniyor");
			return EL_AYRISTIR_HATA;
		}
		if (buton_coz(arg1, &cikti->buton) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Geçersiz fare düğmesi (yalnızca L, R, M)");
			return EL_AYRISTIR_HATA;
		}
		cikti->tur = is_down ? EL_KMT_BTN_DOWN : EL_KMT_BTN_UP;
		return EL_AYRISTIR_TAMAM;
	}

	if (strcmp(belirtec, "KEY_DOWN") == 0 || strcmp(belirtec, "KEY_UP") == 0) {
		int is_down = (strcmp(belirtec, "KEY_DOWN") == 0);
		if (sonraki_sozcuk(&imlec, arg1, sizeof(arg1)) <= 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Eksik tarama kodu parametresi");
			return EL_AYRISTIR_HATA;
		}
		if (sonraki_sozcuk(&imlec, fazlalik, sizeof(fazlalik)) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Fazla parametre: yalnızca tek tarama kodu bekleniyor");
			return EL_AYRISTIR_HATA;
		}
		if (tam_sayi_coz(arg1, 0, &cikti->a) != 0) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Geçersiz tarama kodu sayısı");
			return EL_AYRISTIR_HATA;
		}
		if (cikti->a < EL_TUS_EN_AZ || cikti->a > EL_TUS_EN_FAZLA) {
			hata_yaz(hata_tamponu, hata_boyut,
				 "Tarama kodu sınır dışında (1..248 olmalı)");
			return EL_AYRISTIR_HATA;
		}
		cikti->tur = is_down ? EL_KMT_KEY_DOWN : EL_KMT_KEY_UP;
		return EL_AYRISTIR_TAMAM;
	}

	hata_yaz(hata_tamponu, hata_boyut, "Bilinmeyen komut");
	return EL_AYRISTIR_HATA;
}

int el_bagil_sinir_hesapla(int *imlec_x, int *imlec_y, int ekran_g, int ekran_y,
			   int dx, int dy, int *uyg_dx, int *uyg_dy)
{
	int carpti = 0;
	int sekme_x;
	int sekme_y;
	long hedef_x;
	long hedef_y;

	if (imlec_x == NULL || imlec_y == NULL || uyg_dx == NULL || uyg_dy == NULL ||
	    ekran_g < 2 || ekran_y < 2) {
		if (uyg_dx != NULL) {
			*uyg_dx = 0;
		}
		if (uyg_dy != NULL) {
			*uyg_dy = 0;
		}
		return 0;
	}

	sekme_x = (ekran_g - 1 >= EL_GERI_SEKME_PX) ? EL_GERI_SEKME_PX : (ekran_g - 1);
	sekme_y = (ekran_y - 1 >= EL_GERI_SEKME_PX) ? EL_GERI_SEKME_PX : (ekran_y - 1);

	hedef_x = (long)*imlec_x + (long)dx;
	hedef_y = (long)*imlec_y + (long)dy;

	if (hedef_x >= (long)(ekran_g - 1) || (*imlec_x >= ekran_g - 1 && dx > 0)) {
		*uyg_dx = -sekme_x;
		*imlec_x = (ekran_g - 1) - sekme_x;
		carpti = 1;
	} else if (hedef_x <= 0 || (*imlec_x <= 0 && dx < 0)) {
		*uyg_dx = sekme_x;
		*imlec_x = sekme_x;
		carpti = 1;
	} else {
		*uyg_dx = dx;
		*imlec_x = (int)hedef_x;
	}

	if (hedef_y >= (long)(ekran_y - 1) || (*imlec_y >= ekran_y - 1 && dy > 0)) {
		*uyg_dy = -sekme_y;
		*imlec_y = (ekran_y - 1) - sekme_y;
		carpti = 1;
	} else if (hedef_y <= 0 || (*imlec_y <= 0 && dy < 0)) {
		*uyg_dy = sekme_y;
		*imlec_y = sekme_y;
		carpti = 1;
	} else {
		*uyg_dy = dy;
		*imlec_y = (int)hedef_y;
	}

	return carpti;
}
