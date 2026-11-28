#include "../src/el.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void gecerli_komutlari_sinama(void)
{
	el_komut k;
	char hata[128];

	assert(el_satir_ayristir("", &k, hata, sizeof(hata)) == EL_AYRISTIR_BOS);
	assert(el_satir_ayristir("   \t  ", &k, hata, sizeof(hata)) == EL_AYRISTIR_BOS);
	assert(el_satir_ayristir("# yorum satırı", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_BOS);
	assert(el_satir_ayristir("  # girintili yorum", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_BOS);

	assert(el_satir_ayristir("MOVE_ABS 400 300", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_MOVE_ABS && k.a == 400 && k.b == 300);

	assert(el_satir_ayristir("  MOVE_REL   -25\t 42  ", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_MOVE_REL && k.a == -25 && k.b == 42);

	assert(el_satir_ayristir("BTN_DOWN L", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_BTN_DOWN && k.buton == EL_BTN_SOL);

	assert(el_satir_ayristir("BTN_UP R", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_BTN_UP && k.buton == EL_BTN_SAG);

	assert(el_satir_ayristir("BTN_DOWN M", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_BTN_DOWN && k.buton == EL_BTN_ORTA);

	assert(el_satir_ayristir("KEY_DOWN 30", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_KEY_DOWN && k.a == 30);

	assert(el_satir_ayristir("KEY_UP 0x1e", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.tur == EL_KMT_KEY_UP && k.a == 0x1e);

	assert(el_satir_ayristir("KEY_DOWN 1", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.a == 1);

	assert(el_satir_ayristir("KEY_UP 248", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_TAMAM);
	assert(k.a == 248);
}

static void hatali_komutlari_sinama(void)
{
	el_komut k;
	char hata[128];

	assert(el_satir_ayristir(NULL, &k, hata, sizeof(hata)) == EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("BILINMEYEN 1 2", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("MOVE_ABS 10", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("MOVE_ABS 10 20 30", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("MOVE_ABS 10 abc", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("MOVE_REL 99999999999999999999 0", &k, hata,
				 sizeof(hata)) == EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("BTN_DOWN", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("BTN_DOWN X", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("BTN_UP L R", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("KEY_DOWN", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("KEY_DOWN 0", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("KEY_DOWN 249", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("KEY_UP -5", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(el_satir_ayristir("KEY_UP 30 fazla", &k, hata, sizeof(hata)) ==
	       EL_AYRISTIR_HATA);
	assert(strlen(hata) > 0);
}

int main(void)
{
	gecerli_komutlari_sinama();
	hatali_komutlari_sinama();
	printf("el: tüm protokol birim testleri geçti.\n");
	return 0;
}
