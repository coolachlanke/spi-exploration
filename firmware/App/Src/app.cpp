#include "app.h"
#include "main.h"
#include "usbd_core.h"

#include <cstdint>

extern "C" USBD_HandleTypeDef hUsbDeviceFS;

namespace {
constexpr std::uint32_t kSystemMemoryAddr = 0x1FFF0000U;

[[noreturn]] void jumpToBootloader() {
  USBD_Stop(&hUsbDeviceFS);
  USBD_DeInit(&hUsbDeviceFS);
  HAL_Delay(100U);

  __disable_irq();
  HAL_RCC_DeInit();
  HAL_DeInit();
  SysTick->CTRL = 0U;
  SysTick->LOAD = 0U;
  SysTick->VAL = 0U;
  NVIC->ICER[0] = 0xFFFFFFFFU;
  NVIC->ICPR[0] = 0xFFFFFFFFU;

  __HAL_RCC_SYSCFG_CLK_ENABLE();
  __HAL_SYSCFG_REMAPMEMORY_SYSTEMFLASH();

  const std::uint32_t *const vectorTable =
      reinterpret_cast<const std::uint32_t *>(kSystemMemoryAddr);
  using ResetHandler = void (*)();
  const auto resetHandler = reinterpret_cast<ResetHandler>(vectorTable[1]);

  __set_MSP(vectorTable[0]);
  __enable_irq();
  resetHandler();

  while (true) {
  }
}

constexpr std::uint32_t kHeartbeatPeriodMs = 500U;
std::uint32_t gLastToggleMs = 0U;
} // namespace

void appInit(void) {
  HAL_Delay(10U);
  if (HAL_GPIO_ReadPin(USER_BTN_GPIO_Port, USER_BTN_Pin) == GPIO_PIN_RESET) {
    jumpToBootloader();
  }
}

// Superloop
void appTick(void) {
  const std::uint32_t nowMs = HAL_GetTick();

  // Heartbeat LED task
  if (nowMs - gLastToggleMs >= kHeartbeatPeriodMs) {
    gLastToggleMs = nowMs;
    HAL_GPIO_TogglePin(MCU_LED_1_GPIO_Port, MCU_LED_1_Pin);
  }
}
