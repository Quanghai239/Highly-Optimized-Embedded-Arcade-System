#include "button.h"

uint8_t button_init(button_t* button, uint32_t u, uint8_t id, pf_button_ctrl init, pf_button_read read, pf_button_callback callback) {
	button->enable		=	BUTTON_DISABLE;
	button->id			=	id;
	button->counter		=	0;
	button->unit		=	u;
	button->state		=	BUTTON_SW_STATE_RELEASED;
	button->counter_enable  = BUTTON_ENABLE;

	// Mặc định tắt tính năng Auto-Repeat
	button->auto_repeat_enable = 0;
	button->repeat_delay = 0;
	button->repeat_rate = 0;
	button->repeat_counter = 0;

	button->init		=	init;
	button->read		=	read;
	button->callback	=	callback;

	if (button->init) button->init();
	else return BUTTON_DRIVER_NG;
	if (!button->read) return BUTTON_DRIVER_NG;
	if (!button->callback) return BUTTON_DRIVER_NG;
	return BUTTON_DRIVER_OK;
}

// Cấp quyền cấu hình Auto-Repeat từ Application Layer
void button_set_auto_repeat(button_t* button, uint8_t enable, uint32_t delay, uint32_t rate) {
	button->auto_repeat_enable = enable;
	button->repeat_delay = delay;
	button->repeat_rate = rate;
}

void button_enable(button_t* button) { button->enable = BUTTON_ENABLE; }
void button_disable(button_t* button) { button->enable = BUTTON_DISABLE; }

void button_timer_polling(button_t* button) {
	uint8_t hw_button_state;
	if (button->enable == BUTTON_ENABLE) {
		hw_button_state = button->read();

		/* Nhấn nút (Hard button pressed) */
		if (hw_button_state == BUTTON_HW_STATE_PRESSED) {
			if (button->counter_enable == BUTTON_ENABLE) {
				button->counter += button->unit;

				/* Xử lý Long Press */
				if (button->counter == BUTTON_LONG_PRESS_TIME && button->state != BUTTON_SW_STATE_LONG_PRESSED) {
					button->enable			= BUTTON_DISABLE;
					button->state			= BUTTON_SW_STATE_LONG_PRESSED;
					button->callback(button);
					button->state			= BUTTON_SW_STATE_PRESSED;
					button->enable			= BUTTON_ENABLE;
				}
				/* Xử lý Single Press (Bấm phát ăn luôn) */
				else if (button->counter >= BUTTON_SHORT_PRESS_MIN_TIME && button->state != BUTTON_SW_STATE_PRESSED) {
					button->enable			= BUTTON_DISABLE;
					button->state			= BUTTON_SW_STATE_PRESSED;
					button->callback(button);
					button->enable			= BUTTON_ENABLE;
					button->repeat_counter  = 0; // Reset bộ đếm Turbo
				}
				/* XỬ LÝ AUTO-REPEAT (Di chuyển game trơn tru) */
				else if (button->state == BUTTON_SW_STATE_PRESSED && button->auto_repeat_enable) {
					// Nếu đã giữ nút vượt qua ngưỡng Delay (VD: 150ms)
					if (button->counter >= button->repeat_delay) {
						button->repeat_counter += button->unit;
						// Liên tục nhả sự kiện theo Rate (VD: Mỗi 25ms)
						if (button->repeat_counter >= button->repeat_rate) {
							button->repeat_counter = 0; // Reset lại nhịp đếm Turbo
							button->enable = BUTTON_DISABLE;
							button->callback(button);   // <--- GỌI CALLBACK DI CHUYỂN
							button->enable = BUTTON_ENABLE;
						}
					}
				}
			}
		}
		/* Thả nút (Hard button released) */
		else {
			button->state = BUTTON_SW_STATE_RELEASED;
			if (button->counter > BUTTON_SHORT_PRESS_MIN_TIME){
				button->enable = BUTTON_DISABLE;
				button->callback(button);
			}
			button->counter			= 0;
			button->repeat_counter  = 0; // Clear bộ đếm Turbo
			button->counter_enable	= BUTTON_ENABLE;
			button->enable			= BUTTON_ENABLE;
		}
	}
}
