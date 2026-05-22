#include "app_clock.h"
#include "chuongtrinhchinh.h"
#include "oled_ak.h"
#include "buzzer.h"
#include "stm32l1xx_hal.h"
#include <stdio.h>

extern RTC_HandleTypeDef hrtc;
static uint8_t is_clock_initialized = 0;

/* Định nghĩa các trạng thái nội bộ của App Đồng hồ */
typedef enum {
    CLOCK_SUB_MENU = 0,    /* Màn hình lựa chọn (1.Xem Giờ / 2.Sửa Giờ / 3.Thoát) */
    CLOCK_SUB_VIEW,        /* Màn hình xem giờ thực tế */
    CLOCK_SUB_EDIT         /* Màn hình cấu hình chỉnh sửa thời gian */
} ClockSubState_t;

static ClockSubState_t clock_sub_state = CLOCK_SUB_MENU;
static uint8_t clock_menu_cursor = 0;

/* Các biến phục vụ cấu hình sửa giờ */
static uint8_t edit_field = 0; /* 0:Giờ, 1:Phút, 2:Giây, 3:Ngày, 4:Tháng, 5:Năm */
static RTC_TimeTypeDef editTime;
static RTC_DateTypeDef editDate;

/* ====================================================================
 * HÀM KHỞI TẠO GIỜ LÊN NGUỒN LẦN ĐẦU
 * ==================================================================== */
void App_Clock_Init(void) {
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) != 0x32F2) {
        RTC_TimeTypeDef sTime = {0};
        RTC_DateTypeDef sDate = {0};

        sTime.Hours = 22;
        sTime.Minutes = 47;
        sTime.Seconds = 0;
        sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
        sTime.StoreOperation = RTC_STOREOPERATION_RESET;
        HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN);

        sDate.WeekDay = RTC_WEEKDAY_SATURDAY;
        sDate.Month = RTC_MONTH_MAY;
        sDate.Date = 16;
        sDate.Year = 26;
        HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, 0x32F2);
    }
    is_clock_initialized = 1;
}

/* ====================================================================
 * HÀM ĐIỀU KHIỂN VÒNG ĐỜI ĐỒNG HỒ ĐA CHỨC NĂNG (CHUẨN C89)
 * ==================================================================== */
void Clock_Display_Handler(uint32_t events) {
    /* Tuân thủ C89: Khai báo toàn bộ biến lên đầu hàm */
    char time_str[30];
    char date_str[30];
    static RTC_TimeTypeDef sTime = {0};
    static RTC_DateTypeDef sDate = {0};
    static uint32_t last_rtc_read = 0;
    if (!is_clock_initialized) {
        App_Clock_Init();
    }

    /* VÒNG LẶP STATE MACHINE NỘI BỘ QUẢN LÝ APP CLOCK */
    switch (clock_sub_state) {

        /* ------------------------------------------------------------
         * TRẠNG THÁI 1: MENU LỰA CHỌN CỦA ĐỒNG HỒ
         * ------------------------------------------------------------ */
        case CLOCK_SUB_MENU:
            if (events & EVT_BIT_UP) {
                clock_menu_cursor = (clock_menu_cursor == 0) ? 2 : clock_menu_cursor - 1;
                Buzzer_Play(BUZZER_SOUND_CLICK);
            }
            if (events & EVT_BIT_DOWN) {
                clock_menu_cursor = (clock_menu_cursor == 2) ? 0 : clock_menu_cursor + 1;
                Buzzer_Play(BUZZER_SOUND_CLICK);
            }

            OLED_AK_SetCursor(26, 4);
            OLED_AK_WriteString("CLOCK OPTIONS");

            OLED_AK_DrawRect(5, 16, 118, 13, OLED_AK_COLOR_WHITE);
            OLED_AK_SetCursor(12, 19);
            OLED_AK_WriteString("1. VIEW TIME");

            OLED_AK_DrawRect(5, 31, 118, 13, OLED_AK_COLOR_WHITE);
            OLED_AK_SetCursor(12, 34);
            OLED_AK_WriteString("2. ADJUST TIME");

            OLED_AK_DrawRect(5, 46, 118, 13, OLED_AK_COLOR_WHITE);
            OLED_AK_SetCursor(12, 49);
            OLED_AK_WriteString("3. BACK TO MENU");

            /* Vẽ con trỏ chỉ vị trí */
            if (clock_menu_cursor == 0) {
                OLED_AK_DrawRect(4, 15, 120, 15, OLED_AK_COLOR_WHITE);
                OLED_AK_SetCursor(110, 19); OLED_AK_WriteString("<");
            } else if (clock_menu_cursor == 1) {
                OLED_AK_DrawRect(4, 30, 120, 15, OLED_AK_COLOR_WHITE);
                OLED_AK_SetCursor(110, 34); OLED_AK_WriteString("<");
            } else if (clock_menu_cursor == 2) {
                OLED_AK_DrawRect(4, 45, 120, 15, OLED_AK_COLOR_WHITE);
                OLED_AK_SetCursor(110, 49); OLED_AK_WriteString("<");
            }

            /* Xử lý nhấn chọn (Nút 1) */
            if (events & EVT_BIT_SHOOT) {
                Buzzer_Play(BUZZER_SOUND_CLICK);
                if (clock_menu_cursor == 0) {
                    clock_sub_state = CLOCK_SUB_VIEW; /* Chuyển sang xem giờ */
                } else if (clock_menu_cursor == 1) {
                    /* Đọc thời gian hiện tại nạp vào bộ đệm sửa đổi trước */
                    HAL_RTC_GetTime(&hrtc, &editTime, RTC_FORMAT_BIN);
                    HAL_RTC_GetDate(&hrtc, &editDate, RTC_FORMAT_BIN);
                    edit_field = 0; /* Bắt đầu sửa từ mục Giờ */
                    clock_sub_state = CLOCK_SUB_EDIT;
                } else if (clock_menu_cursor == 2) {
                    current_state = STATE_MAIN_MENU; /* Thoát hẳn ra ngoài hệ thống */
                }
            }
            break;

        /* ------------------------------------------------------------
         * TRẠNG THÁI 2: XEM GIỜ THỰC TẾ
         * ------------------------------------------------------------ */
        case CLOCK_SUB_VIEW:
                    /* THUẬT TOÁN GIẢM TẢI: Chỉ kết nối vào lõi RTC mỗi 200ms */
                    if (HAL_GetTick() - last_rtc_read >= 200) {
                        HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
                        HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
                        last_rtc_read = HAL_GetTick();
                    }

                    OLED_AK_DrawRect(0, 0, 127, 63, OLED_AK_COLOR_WHITE);
                    OLED_AK_DrawRect(2, 2, 123, 59, OLED_AK_COLOR_WHITE);

                    OLED_AK_SetCursor(30, 8);
                    OLED_AK_WriteString("VIETNAM TIME");
                    OLED_AK_DrawLine(25, 18, 102, 18, OLED_AK_COLOR_WHITE);

                    sprintf(time_str, "%02d:%02d:%02d", sTime.Hours, sTime.Minutes, sTime.Seconds);
                    OLED_AK_SetCursor(38, 26);
                    OLED_AK_WriteString(time_str);

                    sprintf(date_str, "%02d/%02d/20%02d", sDate.Date, sDate.Month, sDate.Year);
                    OLED_AK_SetCursor(32, 42);
                    OLED_AK_WriteString(date_str);

                    if (events & EVT_BIT_SHOOT) {
                        Buzzer_Play(BUZZER_SOUND_CLICK);
                        clock_sub_state = CLOCK_SUB_MENU;
                    }
                    break;

        /* ------------------------------------------------------------
         * TRẠNG THÁI 3: GIAO DIỆN SỬA GIỜ / NGÀY THÁNG NĂM
         * ------------------------------------------------------------ */
        case CLOCK_SUB_EDIT:
            /* Khối xử lý TĂNG giá trị khi nhấn nút LÊN */
            if (events & EVT_BIT_UP) {
                Buzzer_Play(BUZZER_SOUND_CLICK);
                if (edit_field == 0) editTime.Hours = (editTime.Hours >= 23) ? 0 : editTime.Hours + 1;
                else if (edit_field == 1) editTime.Minutes = (editTime.Minutes >= 59) ? 0 : editTime.Minutes + 1;
                else if (edit_field == 2) editTime.Seconds = (editTime.Seconds >= 59) ? 0 : editTime.Seconds + 1;
                else if (edit_field == 3) editDate.Date = (editDate.Date >= 31) ? 1 : editDate.Date + 1;
                else if (edit_field == 4) editDate.Month = (editDate.Month >= 12) ? 1 : editDate.Month + 1;
                else if (edit_field == 5) editDate.Year = (editDate.Year >= 99) ? 0 : editDate.Year + 1;
            }
            /* Khối xử lý GIẢM giá trị khi nhấn nút XUỐNG */
            if (events & EVT_BIT_DOWN) {
                Buzzer_Play(BUZZER_SOUND_CLICK);
                if (edit_field == 0) editTime.Hours = (editTime.Hours == 0) ? 23 : editTime.Hours - 1;
                else if (edit_field == 1) editTime.Minutes = (editTime.Minutes == 0) ? 59 : editTime.Minutes - 1;
                else if (edit_field == 2) editTime.Seconds = (editTime.Seconds == 0) ? 59 : editTime.Seconds - 1;
                else if (edit_field == 3) editDate.Date = (editDate.Date == 1) ? 31 : editDate.Date - 1;
                else if (edit_field == 4) editDate.Month = (editDate.Month == 1) ? 12 : editDate.Month - 1;
                else if (edit_field == 5) editDate.Year = (editDate.Year == 0) ? 99 : editDate.Year - 1;
            }

            /* Khối xử lý CHUYỂN MỤC khi nhấn NÚT 1 */
            if (events & EVT_BIT_SHOOT) {
                Buzzer_Play(BUZZER_SOUND_CLICK);
                edit_field++;
                if (edit_field > 5) {
                    /* Đã cấu hình xong mục cuối cùng (Năm) -> Thực hiện lưu vào chip */
                    editTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
                    editTime.StoreOperation = RTC_STOREOPERATION_RESET;
                    HAL_RTC_SetTime(&hrtc, &editTime, RTC_FORMAT_BIN);
                    HAL_RTC_SetDate(&hrtc, &editDate, RTC_FORMAT_BIN);

                    /* Ghi đè khóa bảo vệ Backup Register để đồng bộ */
                    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, 0x32F2);

                    /* Quay về Menu con */
                    clock_sub_state = CLOCK_SUB_MENU;
                }
            }

            /* HIỂN THỊ ĐỒ HỌA MÀN HÌNH SỬA GIỜ ĐỘC QUYỀN */
            OLED_AK_DrawRect(0, 0, 127, 63, OLED_AK_COLOR_WHITE);
            OLED_AK_SetCursor(23, 4);
            OLED_AK_WriteString("ADJUST CLOCK");
            OLED_AK_DrawLine(10, 14, 118, 14, OLED_AK_COLOR_WHITE);

            /* Định dạng chuỗi hiển thị Giờ động dựa trên mục được chọn */
            if (edit_field == 0) sprintf(time_str, "TIME: [%02d]:%02d:%02d", editTime.Hours, editTime.Minutes, editTime.Seconds);
            else if (edit_field == 1) sprintf(time_str, "TIME: %02d:[%02d]:%02d", editTime.Hours, editTime.Minutes, editTime.Seconds);
            else if (edit_field == 2) sprintf(time_str, "TIME: %02d:%02d:[%02d]", editTime.Hours, editTime.Minutes, editTime.Seconds);
            else sprintf(time_str, "TIME: %02d:%02d:%02d", editTime.Hours, editTime.Minutes, editTime.Seconds);

            OLED_AK_SetCursor(14, 24);
            OLED_AK_WriteString(time_str);

            /* Định dạng chuỗi hiển thị Ngày tháng năm động dựa trên mục được chọn */
            if (edit_field == 3) sprintf(date_str, "DATE: [%02d]/%02d/20%02d", editDate.Date, editDate.Month, editDate.Year);
            else if (edit_field == 4) sprintf(date_str, "DATE: %02d/[%02d]/20%02d", editDate.Date, editDate.Month, editDate.Year);
            else if (edit_field == 5) sprintf(date_str, "DATE: %02d/%02d/[20%02d]", editDate.Date, editDate.Month, editDate.Year);
            else sprintf(date_str, "DATE: %02d/%02d/20%02d", editDate.Date, editDate.Month, editDate.Year);

            OLED_AK_SetCursor(14, 40);
            OLED_AK_WriteString(date_str);

            OLED_AK_SetCursor(16, 54);
            OLED_AK_WriteString("[BTN1] NEXT FIELD");
            break;

        default:
            break;
    }
}
