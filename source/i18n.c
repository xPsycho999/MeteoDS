#include "i18n.h"
#include <nds.h>

Lang g_lang = LANG_EN;

void i18nInit(void) {
	// PersonalData->language is the firmware UI language bitfield. The DS order is
	// 0=JP, 1=EN, 2=FR, 3=DE, 4=IT, 5=ES, 6=ZH (7=KO on DSi). German = 3.
	if (PersonalData->language == 3)
		g_lang = LANG_DE;
}

const char *tr(const char *de, const char *en) {
	return (g_lang == LANG_DE) ? de : en;
}
