/* slippi_online/so_provider.c: see so_provider.h */
#include "so_provider.h"

#include <stdio.h>

SoSwitchResult so_provider_check(int off, int in_match, int have_account, int from, int to)
{
	if (off)
		return SO_SWITCH_OFF;
	if (from == to)
		return SO_SWITCH_SAME;
	if (in_match)
		return SO_SWITCH_BUSY;
	if (to == SO_PROVIDER_SLIPPI_ID && !have_account)
		return SO_SWITCH_NO_ACCOUNT;
	return SO_SWITCH_OK;
}

const char *so_provider_name(int provider)
{
	return provider == SO_PROVIDER_YOUGAME_ID ? "YouGame" : "Slippi";
}

void so_provider_hint(int provider, int have_account, char *out, int size)
{
	if (size <= 0)
		return;
	if (provider == SO_PROVIDER_YOUGAME_ID && !have_account)
		snprintf(out, (size_t)size, "YouGame Online   (Slippi: copy user.json)");
	else
		snprintf(out, (size_t)size, "%s Online   Z: %s", so_provider_name(provider),
			so_provider_name(!provider));
}

const char *so_provider_refusal(SoSwitchResult res)
{
	switch (res) {
	case SO_SWITCH_NO_ACCOUNT:
		return "Slippi needs user.json in apps/melee/slippi";
	case SO_SWITCH_BUSY:
		return "Not during a match";
	default:
		return "";
	}
}
