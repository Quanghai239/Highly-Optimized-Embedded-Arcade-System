#ifndef __BUTTON_H__
#define __BUTTON_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>

#define		BUTTON_DRIVER_OK						(0x00)
#define		BUTTON_DRIVER_NG						(0x01)

#define		BUTTON_SHORT_PRESS_MIN_TIME				(20)		/* 20ms */
#define		BUTTON_LONG_PRESS_TIME					(2000)		/* 2s */

#define		BUTTON_DISABLE							(0x00)
#define		BUTTON_ENABLE							(0x01)

#define		BUTTON_HW_STATE_PRESSED					(0x00)
#define		BUTTON_HW_STATE_RELEASED				(0x01)

#define		BUTTON_SW_STATE_PRESSED					(0x00)
#define		BUTTON_SW_STATE_LONG_PRESSED			(0x01)
#define		BUTTON_SW_STATE_RELEASED				(0x02)

typedef void (*pf_button_ctrl)();
typedef uint8_t (*pf_button_read)();
typedef void (*pf_button_callback)(void*);

typedef struct {
	uint8_t id;
	uint8_t enable;
	uint8_t state;
	uint8_t counter_enable;

	uint32_t counter;
	uint32_t unit;

	/* --- THÊM TÍNH NĂNG AUTO REPEAT (TURBO) --- */
	uint8_t  auto_repeat_enable;  // Bật/Tắt tính năng giữ nút liên tục
	uint32_t repeat_delay;        // Thời gian chờ trước khi bắt đầu Turbo (ms)
	uint32_t repeat_rate;         // Tốc độ nhả sự kiện Turbo (ms)
	uint32_t repeat_counter;      // Bộ đếm thời gian nội bộ cho Turbo

	pf_button_ctrl init;
	pf_button_read read;
	pf_button_callback callback;
} button_t;

uint8_t	button_init(button_t* button, uint32_t u, uint8_t id, pf_button_ctrl init, pf_button_read read, pf_button_callback callback);
void	button_enable(button_t* button);
void	button_disable(button_t* button);
void	button_timer_polling(button_t* button);

// Hàm thiết lập tính năng di chuyển liên tục
void button_set_auto_repeat(button_t* button, uint8_t enable, uint32_t delay, uint32_t rate);

#ifdef __cplusplus
}
#endif

#endif //__BUTTON_H__
