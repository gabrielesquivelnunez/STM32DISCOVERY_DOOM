#include "doomgeneric.h"
#include "doomkeys.h"
#include "main.h"
#include "../VirtualJoystick/virtual_joystick.h"
#include "doomtype.h"

void DG_Init()
{
	virtual_joystick_init();
}

void DG_DrawFrame()
{

}

void DG_SleepMs(uint32_t ms)
{
	HAL_Delay(ms);
}

uint32_t DG_GetTicksMs()
{
	return HAL_GetTick();
}


int vj_menu_active(void)
{
	extern boolean menuactive;
	return menuactive ? 1 : 0;
}

int DG_GetKey(int* pressed, unsigned char* key)
{
	extern boolean	menuactive;
	virtual_joystick_event evt;

	evt = virtual_joystick_get_event();

	switch(evt.key)
	{
	case VJ_SCREEN_TOP_LEFT:
	{
		*key = KEY_ESCAPE;
		break;
	}
	case VJ_SCREEN_TOP_RIGHT:
	{
		*key = KEY_TAB;
		break;
	}
	case VJ_SCREEN_BOTTOM_LEFT:
	{
		*key = KEYP_MINUS;
		break;
	}
	case VJ_SCREEN_BOTOM_RIGHT:
	{
		*key = KEYP_PLUS;
		break;
	}
	case VJ_PUSH_BUTTON:
	{
		if(menuactive)
		{
			*key = KEY_ENTER;
		}
		else
		{
			*key = KEY_FIRE;
		}

		break;
	}
	case VJ_SCREEN_UP:
	{
		*key = KEY_UPARROW;
		break;
	}
	case VJ_SCREEN_DOWN:
	{
		*key = KEY_DOWNARROW;
		break;
	}
	case VJ_SCREEN_LEFT:
	{
		*key = KEY_LEFTARROW;

		break;
	}
	case VJ_SCREEN_RIGHT:
	{
		*key = KEY_RIGHTARROW;
		break;
	}
	case VJ_SCREEN_CENTER:
	{
		if(menuactive)
		{
			*key = KEY_ENTER;
		}
		else
		{
			*key = KEY_USE;
		}
		break;
	}
	case VJ_JOY_UP:
	{
		*key = KEY_UPARROW;
		break;
	}
	case VJ_JOY_DOWN:
	{
		*key = KEY_DOWNARROW;
		break;
	}
	case VJ_JOY_LEFT:
	{
		*key = KEY_LEFTARROW;
		break;
	}
	case VJ_JOY_RIGHT:
	{
		*key = KEY_RIGHTARROW;
		break;
	}
	case VJ_JOY_BUTTON:
	{
		/* En el juego: siguiente arma (KEYP_PLUS = key_nextweapon).
		 * En menus: Enter.
		 * Se recuerda la tecla enviada al presionar para soltar la misma,
		 * aunque menuactive cambie entre ambos eventos. */
		static unsigned char joy_btn_key = KEYP_PLUS;

		if(evt.event_type == VJ_PRESSED)
		{
			extern void hwj_measure_button_delivered(void);

			joy_btn_key = menuactive ? KEY_ENTER : KEYP_PLUS;
			hwj_measure_button_delivered();
		}

		*key = joy_btn_key;
		break;
	}
	default:
	{
		return 0;
	}
	}

	*pressed = evt.event_type == VJ_PRESSED;

	return 1;
}

void DG_SetWindowTitle(const char * title)
{

}
