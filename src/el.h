#ifndef EL_H
#define EL_H

#include <stdint.h>

#define EL_SURUM "0.1.0"
#define EL_TUS_EN_AZ 1
#define EL_TUS_EN_FAZLA 248
#define EL_GERI_SEKME_PX 20
#define EL_SINIR_PAYI_PX 10
#define EL_YUMUSAK_ADIM_AZAMI 24

/* Desteklenen donanım girdi komutları */
typedef enum {
	EL_KMT_BOS = 0,
	EL_KMT_MOVE_ABS,
	EL_KMT_MOVE_REL,
	EL_KMT_BTN_DOWN,
	EL_KMT_BTN_UP,
	EL_KMT_KEY_DOWN,
	EL_KMT_KEY_UP
} el_komut_turu;

/* Fare düğmesi tanımları */
typedef enum {
	EL_BTN_SOL = 0,
	EL_BTN_SAG = 1,
	EL_BTN_ORTA = 2
} el_buton;

/* Ayrıştırılmış tek bir protokol komutu */
typedef struct {
	el_komut_turu tur;
	int a;          /* MOVE_ABS: X, MOVE_REL: dX, KEY_*: tarama kodu */
	int b;          /* MOVE_ABS: Y, MOVE_REL: dY */
	el_buton buton; /* BTN_DOWN / BTN_UP için L|R|M */
} el_komut;

/* Ayrıştırma sonucu */
typedef enum {
	EL_AYRISTIR_TAMAM = 0,
	EL_AYRISTIR_BOS = 1,
	EL_AYRISTIR_HATA = -1
} el_ayristir_sonuc;

/*
 * Tek bir komut satırını ayrıştırır.
 * Boş satırlar ve '#' ile başlayan yorumlar EL_AYRISTIR_BOS döner.
 * Hata durumunda hata_tamponu doldurulur ve EL_AYRISTIR_HATA döner.
 */
el_ayristir_sonuc el_satir_ayristir(const char *satir, el_komut *cikti,
				    char *hata_tamponu, unsigned long hata_boyut);

/* Sanal /dev/uinput aygıt grubu durumu */
typedef struct {
	int fd_klavye;
	int fd_fare_bagil;
	int fd_fare_mutlak;
	int ekran_genislik;
	int ekran_yukseklik;
	int imlec_x;
	int imlec_y;
	int son_mutlak_x;
	int son_mutlak_y;
	int mutlak_ilklendi;
	uint64_t olay_sayisi;
	uint8_t basili_buton[3];
	uint8_t basili_tus[EL_TUS_EN_FAZLA + 1];
	int ayrinti;
} el_uinput_aygit;

/* Çekirdekten (fb0 / drm) ekran çözünürlüğünü okur; bulamazsa 1920x1200 döner. */
void el_ekran_boyutu_bul(int *genislik, int *yukseklik);

/*
 * /dev/uinput üzerinde üç sanal USB girdi aygıtı oluşturur:
 *   - el-klavye (EV_KEY)
 *   - el-fare-bagil (EV_REL + BTN_*)
 *   - el-fare-mutlak (EV_ABS + INPUT_PROP_DIRECT + BTN_*)
 * Başarıda 0, hatada -1 döner.
 */
int el_uinput_ac(el_uinput_aygit *aygit, int genislik, int yukseklik,
		 unsigned int bekle_ms, int ayrinti);

/* Ayrıştırılmış komutu çekirdeğe olay olarak yazar. Başarıda 0, hatada -1 döner. */
int el_uinput_uygula(el_uinput_aygit *aygit, const el_komut *komut);

/* Basılı kalmış tüm tuş ve düğmeleri bırakır, aygıtları yok eder ve kapatır. */
void el_uinput_kapat(el_uinput_aygit *aygit);

/*
 * Bağıl hareket komutunu ekran sınırlarına göre denetler (propriyosepsiyon).
 * Ekran sınırına dayanıldığında dışa gidiş engellenir ve ters yöne
 * EL_GERI_SEKME_PX geri sekme hesaplanır. Sınır teması olduysa 1, yoksa 0 döner.
 */
int el_bagil_sinir_hesapla(int *imlec_x, int *imlec_y, int ekran_g, int ekran_y,
			   int dx, int dy, int *uyg_dx, int *uyg_dy);

/* Milisaniye cinsinden POSIX nanosleep beklemesi */
void el_uyku_ms(unsigned int ms);

#endif /* EL_H */
