/* Calls that have nothing to do here: every one of these names is the same three bytes, "return 0". */
        .text
/* ST's library: clocks, pins, converters, CAN, DMA */
        .globl  HAL_ADCEx_Calibration_Start
HAL_ADCEx_Calibration_Start:
        .globl  HAL_DAC_ConfigChannel
HAL_DAC_ConfigChannel:
        .globl  HAL_DAC_IRQHandler
HAL_DAC_IRQHandler:
        .globl  HAL_DAC_Init
HAL_DAC_Init:
        .globl  HAL_DAC_Start
HAL_DAC_Start:
        .globl  HAL_DMA2D_ConfigLayer
HAL_DMA2D_ConfigLayer:
        .globl  HAL_DMA2D_Init
HAL_DMA2D_Init:
        .globl  HAL_FDCAN_AddMessageToTxFifoQ
HAL_FDCAN_AddMessageToTxFifoQ:
        .globl  HAL_FDCAN_ConfigFilter
HAL_FDCAN_ConfigFilter:
        .globl  HAL_FDCAN_ConfigGlobalFilter
HAL_FDCAN_ConfigGlobalFilter:
        .globl  HAL_FDCAN_DeInit
HAL_FDCAN_DeInit:
        .globl  HAL_FDCAN_GetRxFifoFillLevel
HAL_FDCAN_GetRxFifoFillLevel:
        .globl  HAL_FDCAN_GetRxMessage
HAL_FDCAN_GetRxMessage:
        .globl  HAL_FDCAN_IRQHandler
HAL_FDCAN_IRQHandler:
        .globl  HAL_FDCAN_Init
HAL_FDCAN_Init:
        .globl  HAL_FDCAN_Start
HAL_FDCAN_Start:
        .globl  HAL_FDCAN_Stop
HAL_FDCAN_Stop:
        .globl  HAL_FLASH_IRQHandler
HAL_FLASH_IRQHandler:
        .globl  HAL_FLASH_Unlock
HAL_FLASH_Unlock:
        .globl  HAL_GPIO_EXTI_IRQHandler
HAL_GPIO_EXTI_IRQHandler:
        .globl  HAL_I2CEx_ConfigAnalogFilter
HAL_I2CEx_ConfigAnalogFilter:
        .globl  HAL_I2CEx_ConfigDigitalFilter
HAL_I2CEx_ConfigDigitalFilter:
        .globl  HAL_I2C_DeInit
HAL_I2C_DeInit:
        .globl  HAL_I2C_EV_IRQHandler
HAL_I2C_EV_IRQHandler:
        .globl  HAL_I2C_Init
HAL_I2C_Init:
        .globl  HAL_LTDC_DisableCLUT
HAL_LTDC_DisableCLUT:
        .globl  HAL_LTDC_EnableCLUT
HAL_LTDC_EnableCLUT:
        .globl  HAL_LTDC_IRQHandler
HAL_LTDC_IRQHandler:
        .globl  HAL_MPU_ConfigRegion
HAL_MPU_ConfigRegion:
        .globl  HAL_MPU_Disable
HAL_MPU_Disable:
        .globl  HAL_MPU_Enable
HAL_MPU_Enable:
        .globl  HAL_NVIC_DisableIRQ
HAL_NVIC_DisableIRQ:
        .globl  HAL_NVIC_EnableIRQ
HAL_NVIC_EnableIRQ:
        .globl  HAL_NVIC_SetPriority
HAL_NVIC_SetPriority:
        .globl  HAL_PWREx_ConfigSupply
HAL_PWREx_ConfigSupply:
        .globl  HAL_PWREx_EnableBkUpReg
HAL_PWREx_EnableBkUpReg:
        .globl  HAL_PWREx_EnableUSBVoltageDetector
HAL_PWREx_EnableUSBVoltageDetector:
        .globl  HAL_PWR_EnableBkUpAccess
HAL_PWR_EnableBkUpAccess:
        .globl  HAL_RCCEx_CRSConfig
HAL_RCCEx_CRSConfig:
        .globl  HAL_RCCEx_PeriphCLKConfig
HAL_RCCEx_PeriphCLKConfig:
        .globl  HAL_RCC_ClockConfig
HAL_RCC_ClockConfig:
        .globl  HAL_RCC_DeInit
HAL_RCC_DeInit:
        .globl  HAL_RCC_OscConfig
HAL_RCC_OscConfig:
        .globl  HAL_RNG_Init
HAL_RNG_Init:
        .globl  HAL_RTCEx_SetSmoothCalib
HAL_RTCEx_SetSmoothCalib:
        .globl  HAL_RTC_DeactivateAlarm
HAL_RTC_DeactivateAlarm:
        .globl  HAL_RTC_Init
HAL_RTC_Init:
        .globl  HAL_RTC_SetAlarm
HAL_RTC_SetAlarm:
        .globl  HAL_SDRAM_Init
HAL_SDRAM_Init:
        .globl  HAL_SDRAM_ProgramRefreshRate
HAL_SDRAM_ProgramRefreshRate:
        .globl  HAL_SDRAM_SendCommand
HAL_SDRAM_SendCommand:
        .globl  HAL_SPI_DeInit
HAL_SPI_DeInit:
        .globl  HAL_SPI_Init
HAL_SPI_Init:
        .globl  HAL_SPI_Transmit
HAL_SPI_Transmit:
        .globl  HAL_SetFMCMemorySwappingConfig
HAL_SetFMCMemorySwappingConfig:
        .globl  HAL_TIMEx_ConfigBreakDeadTime
HAL_TIMEx_ConfigBreakDeadTime:
        .globl  HAL_TIMEx_MasterConfigSynchronization
HAL_TIMEx_MasterConfigSynchronization:
        .globl  HAL_TIM_Base_MspDeInit
HAL_TIM_Base_MspDeInit:
        .globl  HAL_TIM_ConfigClockSource
HAL_TIM_ConfigClockSource:
        .globl  HAL_TIM_IRQHandler
HAL_TIM_IRQHandler:
        .globl  HAL_TIM_MspPostInit
HAL_TIM_MspPostInit:
        .globl  HAL_TIM_PWM_ConfigChannel
HAL_TIM_PWM_ConfigChannel:
        .globl  HAL_TIM_PWM_Start
HAL_TIM_PWM_Start:
        .globl  HAL_TIM_PWM_Stop
HAL_TIM_PWM_Stop:
        .globl  HAL_UARTEx_DisableFifoMode
HAL_UARTEx_DisableFifoMode:
        .globl  HAL_UARTEx_EnableFifoMode
HAL_UARTEx_EnableFifoMode:
        .globl  HAL_UARTEx_SetRxFifoThreshold
HAL_UARTEx_SetRxFifoThreshold:
        .globl  HAL_UARTEx_SetTxFifoThreshold
HAL_UARTEx_SetTxFifoThreshold:
/* the USB library */
        .globl  hcd_int_handler
hcd_int_handler:
        .globl  tuh_cdc_itf_get_info
tuh_cdc_itf_get_info:
        .globl  tuh_cdc_rx_enable
tuh_cdc_rx_enable:
        .globl  tuh_cdc_set_baudrate
tuh_cdc_set_baudrate:
        .globl  tuh_cdc_set_control_line_state
tuh_cdc_set_control_line_state:
        .globl  tuh_cdc_set_line_coding
tuh_cdc_set_line_coding:
        .globl  tuh_edpt_open
tuh_edpt_open:
        .globl  tuh_hid_get_protocol
tuh_hid_get_protocol:
        .globl  tuh_hid_get_report
tuh_hid_get_report:
        .globl  tuh_hid_receive_report
tuh_hid_receive_report:
        .globl  tuh_hid_set_protocol
tuh_hid_set_protocol:
        .globl  tuh_hid_set_report
tuh_hid_set_report:
        .globl  tuh_msc_get_block_count
tuh_msc_get_block_count:
        .globl  tuh_msc_get_block_size
tuh_msc_get_block_size:
        .globl  tuh_msc_mounted
tuh_msc_mounted:
        .globl  tuh_msc_read10
tuh_msc_read10:
        .globl  tuh_msc_ready
tuh_msc_ready:
        .globl  tuh_msc_test_unit_ready
tuh_msc_test_unit_ready:
        .globl  tuh_msc_write10
tuh_msc_write10:
        .globl  tuh_speed_get
tuh_speed_get:
        .globl  tusb_rhport_init
tusb_rhport_init:
        .globl  usbbt_claimed
usbbt_claimed:
        .globl  usbbt_close
usbbt_close:
        .globl  usbbt_deinit
usbbt_deinit:
        .globl  usbbt_init
usbbt_init:
        .globl  usbbt_open
usbbt_open:
        .globl  usbbt_set_config
usbbt_set_config:
        .globl  usbbt_xfer_cb
usbbt_xfer_cb:
        .globl  usbh_driver_set_config_complete
usbh_driver_set_config_complete:
        .globl  usbh_edpt_claim
usbh_edpt_claim:
        .globl  usbh_edpt_release
usbh_edpt_release:
        .globl  usbh_edpt_xfer_with_callback
usbh_edpt_xfer_with_callback:
        .globl  usbwifi_claimed
usbwifi_claimed:
        .globl  usbwifi_close
usbwifi_close:
        .globl  usbwifi_deinit
usbwifi_deinit:
        .globl  usbwifi_init
usbwifi_init:
        .globl  usbwifi_open
usbwifi_open:
        .globl  usbwifi_set_config
usbwifi_set_config:
        .globl  usbwifi_xfer_cb
usbwifi_xfer_cb:
/* the network and Bluetooth */
        .globl  BtMouse
BtMouse:
        .globl  MmbrunImage
MmbrunImage:
        .globl  bt_ckbd_set_leds
bt_ckbd_set_leds:
        .globl  bt_keyboard_set_leds
bt_keyboard_set_leds:
        .globl  bt_serial_known
bt_serial_known:
        .globl  bt_serial_port_closed
bt_serial_port_closed:
        .globl  bt_serial_port_opened
bt_serial_port_opened:
        .globl  bt_serial_putc
bt_serial_putc:
        .globl  bt_serial_tx_pending
bt_serial_tx_pending:
        .globl  cyw43_cmm2_waiting
cyw43_cmm2_waiting:
#ifdef __aarch64__
        mov     x0, #0
#else
        xorl    %eax, %eax
#endif
        ret
/* the ends of sections that a CMM2 copies at its start: empty */
        .data
        .globl  _enet
_enet:
        .globl  _enetbss
_enetbss:
        .globl  _enetdata
_enetdata:
        .globl  _etext
_etext:
        .globl  _sinetdata
_sinetdata:
        .globl  _snetbss
_snetbss:
        .globl  _snetdata
_snetdata:
        .quad   0
