#include "app.h"
#include "main.h"
#include "usbd_core.h"

#include <array>
#include <cstddef>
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

struct Led {
  GPIO_TypeDef *mPort;
  std::uint16_t mPin;
};

constexpr std::uint32_t kWaveStepMs = 100U;

const std::array<Led, 4U> kLeds = {{
    {MCU_LED_1_GPIO_Port, MCU_LED_1_Pin},
    {MCU_LED_2_GPIO_Port, MCU_LED_2_Pin},
    {MCU_LED_3_GPIO_Port, MCU_LED_3_Pin},
    {MCU_LED_4_GPIO_Port, MCU_LED_4_Pin},
}};

std::size_t gWaveIndex = 0U;
std::uint32_t gLastWaveStepMs = 0U;
} // namespace

void appInit(void) {
  // Make-shift 'BOOT' functionality using 'USER' button
  HAL_Delay(10U);
  if (HAL_GPIO_ReadPin(USER_BTN_GPIO_Port, USER_BTN_Pin) == GPIO_PIN_RESET) {
    jumpToBootloader();
  }
}

// Superloop
void appTick(void) {
  const std::uint32_t nowMs = HAL_GetTick();

  // Heartbeat LED wave task
  if (nowMs - gLastWaveStepMs >= kWaveStepMs) {
    gLastWaveStepMs = nowMs;
    const Led &led = kLeds[gWaveIndex];
    HAL_GPIO_TogglePin(led.mPort, led.mPin);
    gWaveIndex = (gWaveIndex + 1U) % kLeds.size();
  }
}
