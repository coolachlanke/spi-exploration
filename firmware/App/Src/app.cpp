#include "app.h"
#include "main.h"
#include "spi.h"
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

bool gBmeOk = false;
constexpr std::uint8_t kBmeRegChipId = 0xD0U;
constexpr std::uint8_t kBmeReadBit = 0x80U;
constexpr std::uint8_t kBmeChipIdExpected = 0x60U;
constexpr std::uint32_t kSpiTimeoutMs = 10U;

std::uint8_t bmeReadChipId() {
  const std::array<std::uint8_t, 2U> tx = {
      static_cast<std::uint8_t>(kBmeRegChipId | kBmeReadBit), 0x00U};
  std::array<std::uint8_t, 2U> rx = {0x00U, 0x00U};

  HAL_GPIO_WritePin(SPI_CS_BME_GPIO_Port, SPI_CS_BME_Pin, GPIO_PIN_RESET);
  const HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(
      &hspi1, tx.data(), rx.data(), static_cast<std::uint16_t>(tx.size()),
      kSpiTimeoutMs);
  HAL_GPIO_WritePin(SPI_CS_BME_GPIO_Port, SPI_CS_BME_Pin, GPIO_PIN_SET);

  if (status != HAL_OK) {
    return 0xEEU;
  }

  return rx[1];
}

std::uint8_t gChipId = 0x00U;
std::uint32_t gLastNibbleMs = 0U;
std::uint8_t gNibblePhase = 0U;
constexpr std::uint32_t kNibbleStepMs = 1000U;

void showNibble(const std::uint8_t nibble) {
  for (std::size_t i = 0U; i < kLeds.size(); ++i) {
    const bool on = ((static_cast<unsigned int>(nibble) >> i) & 0x01U) != 0U;
    HAL_GPIO_WritePin(kLeds[i].mPort, kLeds[i].mPin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }
}

} // namespace

void appInit(void) {
  // Make-shift 'BOOT' functionality using 'USER' button
  HAL_Delay(10U);
  if (HAL_GPIO_ReadPin(USER_BTN_GPIO_Port, USER_BTN_Pin) == GPIO_PIN_RESET) {
    jumpToBootloader();
  }

  __HAL_SPI_ENABLE(&hspi1);
  gChipId = bmeReadChipId();
  gBmeOk = (gChipId == kBmeChipIdExpected);
}

// Superloop
void appTick(void) {
  const std::uint32_t nowMs = HAL_GetTick();

  if (nowMs - gLastWaveStepMs >= kWaveStepMs) {
    gLastWaveStepMs = nowMs;

    if (gBmeOk) {
      const Led &led = kLeds[gWaveIndex];
      HAL_GPIO_TogglePin(led.mPort, led.mPin);
      gWaveIndex = (gWaveIndex + 1U) % kLeds.size();
    } else if (nowMs - gLastNibbleMs >= kNibbleStepMs) {
      gLastNibbleMs = nowMs;
      switch (gNibblePhase) {
      case 0U:
        showNibble(static_cast<std::uint8_t>(gChipId >> 4U));
        break;
      case 1U:
        showNibble(static_cast<std::uint8_t>(gChipId & 0x0FU));
        break;
      default:
        showNibble(0x0FU);
        break; // blank gap marks the start
      }
      gNibblePhase = static_cast<std::uint8_t>((gNibblePhase + 1U) % 3U);
    }
  }
}
