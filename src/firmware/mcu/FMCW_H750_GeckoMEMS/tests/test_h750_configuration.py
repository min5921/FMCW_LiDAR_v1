"""Regression checks for CubeMX settings that affect H750 boot and timing."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]


class H750ConfigurationTests(unittest.TestCase):
    def setUp(self):
        self.ioc = dict(line.split('=', 1) for line in
                        (ROOT / 'FMCW_H750_GeckoMEMS.ioc').read_text(encoding='utf-8').splitlines()
                        if '=' in line and not line.startswith('#'))
        self.main = (ROOT / 'Core/Src/main.c').read_text(encoding='utf-8')

    def test_pin_modes_and_generated_spi_configuration_match(self):
        for pin, signal in (('PA5', 'SPI1_SCK'), ('PA7', 'SPI1_MOSI')):
            self.assertEqual(self.ioc[pin + '.Mode'], 'TX_Only_Simplex_Unidirect_Master')
            self.assertEqual(self.ioc[pin + '.Signal'], signal)
        for name, expected in (('Direction', 'SPI_DIRECTION_2LINES_TXONLY'),
                               ('DataSize', 'SPI_DATASIZE_24BIT'),
                               ('BaudRatePrescaler', 'SPI_BAUDRATEPRESCALER_4')):
            self.assertEqual(self.ioc['SPI1.' + name], expected)
            self.assertRegex(self.main, r'hspi1\.Init\.' + name + r'\s*=\s*' + expected + r'\s*;')
        self.assertNotIn('SPI1_MISO', self.ioc.values())

    def test_generated_filter_clock_and_ioc_match(self):
        for name, expected in (('Prescaler', '0'), ('Period', '12999')):
            self.assertEqual(self.ioc['TIM2.' + name], expected)
            self.assertRegex(self.main, r'htim2\.Init\.' + name + r'\s*=\s*' + expected + r'\s*;')
        self.assertEqual(self.ioc[r'TIM2.Pulse-PWM\ Generation1\ CH1'], '6500')
        self.assertEqual(self.ioc[r'TIM2.Pulse-PWM\ Generation3\ CH3'], '6500')
        self.assertRegex(self.main, r'sConfigOC.Pulse\s*=\s*6500\s*;')
        clock = int(self.ioc['RCC.Tim2OutputFreq_Value'])
        divisor = (int(self.ioc['TIM2.Prescaler']) + 1) * (int(self.ioc['TIM2.Period']) + 1)
        self.assertAlmostEqual(clock / divisor, 18461.53846153846)

    def test_uart_and_clock_contract_for_additional_timers(self):
        self.assertEqual(self.ioc['PA0.Signal'], 'UART4_TX')
        self.assertEqual(self.ioc['PA1.Signal'], 'UART4_RX')
        self.assertEqual(self.ioc['UART4.BaudRate'], '115200')
        self.assertEqual(self.ioc['RCC.HCLKFreq_Value'], '240000000')
        self.assertEqual(self.ioc['RCC.Tim1OutputFreq_Value'], '240000000')
        self.assertEqual(self.ioc['RCC.Tim2OutputFreq_Value'], '240000000')
        self.assertEqual(self.ioc['TIM6.Prescaler'], '240-1')
        self.assertEqual(self.ioc['TIM6.Period'], '10-1')
        for name, expected in (('PLLM', 4), ('PLLN', 60), ('PLLP', 2), ('PLLQ', 5)):
            self.assertRegex(self.main, r'RCC_OscInitStruct\.PLL\.' + name + r'\s*=\s*' + str(expected) + r'\s*;')
        self.assertIn('RCC_HCLK_DIV2', self.main)

    def test_all_gecko_resources_exist_in_cubemx(self):
        ips = {value for key, value in self.ioc.items() if re.fullmatch(r'Mcu.IP\d+', key)}
        self.assertTrue({'TIM1', 'TIM2', 'TIM4', 'TIM5', 'TIM6', 'TIM7', 'TIM8', 'IWDG1', 'DMA'} <= ips)
        pins = {value for key, value in self.ioc.items() if re.fullmatch(r'Mcu.Pin\d+', key)}
        for pin, signal, label in (
                ('PA8', 'S_TIM1_CH1', 'GECKO_REF'),
                ('PB6', 'S_TIM4_CH1', 'SOS_IN'),
                ('PA9', 'GPIO_Output', 'M_Btrig'),
                ('PB8', 'GPXTI8', 'GECKO_AT_SPEED'),
                ('PB9', 'GPIO_Output', 'GECKO_POWER'),
                ('PB12', 'GPIO_Output', 'GECKO_ENABLE')):
            self.assertIn(pin, pins)
            self.assertEqual(self.ioc[pin + '.Signal'], signal)
            self.assertEqual(self.ioc[pin + '.GPIO_Label'], label)
        self.assertEqual(self.ioc['PB12.PinState'], 'GPIO_PIN_SET')
        self.assertEqual(self.ioc['PB12.GPIO_ModeDefaultOutputPP'], 'GPIO_MODE_OUTPUT_OD')
        self.assertEqual(self.ioc['PB9.PinState'], 'GPIO_PIN_SET')
        self.assertEqual(self.ioc['PB8.GPIO_ModeDefaultEXTI'], 'GPIO_MODE_IT_RISING_FALLING')
        self.assertEqual(self.ioc['TIM4.Slave_TriggerPolarity'], 'TIM_TRIGGERPOLARITY_FALLING')
        self.assertEqual(self.ioc['TIM4.Slave_TriggerFilter'], '3')
        self.assertNotIn('PB7', pins)
        self.assertNotIn('PB7.Signal', self.ioc)
        self.assertEqual(self.ioc['PA9.PinState'], 'GPIO_PIN_RESET')
        self.assertEqual(self.ioc['VP_TIM4_VS_no_output2.Mode'], 'Output Compare2 No Output')

    def test_gecko_timers_have_generated_initializers(self):
        for timer, prescaler, period in (('TIM1', 3, 39999), ('TIM4', 239, 509),
                                          ('TIM5', 239, 4294967295), ('TIM7', 239, 999),
                                          ('TIM8', 239, 49)):
            self.assertEqual(self.ioc[timer + '.Prescaler'], str(prescaler))
            self.assertEqual(self.ioc[timer + '.Period'], str(period))
            self.assertRegex(self.main, rf'htim{timer[3:]}\.Init\.Prescaler\s*=\s*{prescaler}\s*;')
            self.assertRegex(self.main, rf'htim{timer[3:]}\.Init\.Period\s*=\s*{period}\s*;')
            self.assertEqual(self.main.count(f'  MX_{timer}_Init();'), 1)
        self.assertIn('HAL_TIM_IC_ConfigChannel(&htim4, &sos_input, TIM_CHANNEL_1)', self.main)
        self.assertIn('HAL_TIM_OnePulse_Init(&htim4, TIM_OPMODE_SINGLE)', self.main)
        self.assertEqual(self.main.count('  MX_IWDG1_Init();'), 1)
        board = (ROOT / 'Core/Src/board_h750.c').read_text(encoding='utf-8')
        self.assertNotRegex(board, r'TIM[14578]->(?:PSC|CCMR1)\s*=')
        self.assertNotIn('GPIO_MODE_OUTPUT_PP, GPIO_AF', board)

    def test_generated_msp_programs_timer_alternate_functions(self):
        msp = (ROOT / 'Core/Src/stm32h7xx_hal_msp.c').read_text(encoding='utf-8')
        for pin, function in (('GECKO_REF', 'GPIO_AF1_TIM1'), ('SOS_IN', 'GPIO_AF2_TIM4')):
            self.assertRegex(msp, rf'GPIO_InitStruct.Pin = {pin}_Pin;\s*'
                             r'GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;\s*'
                             r'GPIO_InitStruct.Pull = GPIO_\w+;\s*'
                             r'GPIO_InitStruct.Speed = GPIO_\w+;\s*'
                             rf'GPIO_InitStruct.Alternate = {function};')
        irq = (ROOT / 'Core/Src/stm32h7xx_it.c').read_text(encoding='utf-8')
        for name, priority in (('TIM4', 1), ('TIM7', 3), ('TIM8_UP_TIM13', 2), ('EXTI9_5', 1)):
            self.assertEqual(irq.count(f'void {name}_IRQHandler(void)'), 1)
            self.assertTrue(self.ioc['NVIC.' + name + '_IRQn'].startswith(rf'true\:{priority}\:0\:'))

    def test_shared_pa9_trigger_uses_timer_dma_requests(self):
        msp = (ROOT / 'Core/Src/stm32h7xx_hal_msp.c').read_text(encoding='utf-8')
        self.assertNotIn('B_TRIGGER_Pin', msp)
        self.assertEqual(self.main.count('  MX_DMA_Init();'), 1)
        self.assertLess(self.main.index('  MX_DMA_Init();'), self.main.index('  MX_TIM4_Init();'))
        for index, request in enumerate(('TIM4_CH2', 'TIM4_UP')):
            prefix = f'Dma.{request}.{index}.'
            for name, expected in (('Instance', f'DMA1_Stream{index}'),
                                   ('Direction', 'DMA_MEMORY_TO_PERIPH'),
                                   ('PeriphDataAlignment', 'DMA_PDATAALIGN_WORD'),
                                   ('MemDataAlignment', 'DMA_MDATAALIGN_WORD'),
                                   ('Mode', 'DMA_NORMAL'), ('MemInc', 'DMA_MINC_DISABLE'),
                                   ('PeriphInc', 'DMA_PINC_DISABLE')):
                self.assertEqual(self.ioc[prefix + name], expected)
            self.assertIn('DMA_REQUEST_' + request, msp)
        self.assertIn('HAL_TIM_OC_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_2)', self.main)

    def test_default_debug_keeps_the_realtime_path_optimized(self):
        self.assertEqual(self.ioc['CORTEX_M7.CPU_ICache'], 'Enabled')
        self.assertEqual(self.ioc['CORTEX_M7.CPU_DCache'], 'Disabled')
        self.assertIn('SCB_EnableICache();', self.main)
        irq = (ROOT / 'Core/Src/stm32h7xx_it.c').read_text(encoding='utf-8')
        player = (ROOT / 'Core/Src/frame_player.c').read_text(encoding='utf-8')
        self.assertIn('H750_REALTIME void TIM6_DAC_IRQHandler(void);', irq)
        body = irq.split('/* USER CODE BEGIN TIM6_DAC_IRQn 0 */', 1)[1].split('/* USER CODE END TIM6_DAC_IRQn 0 */', 1)[0]
        self.assertIn('FramePlayer_OnTimTick();', body)
        self.assertIn('return;', body)
        self.assertIn('H750_REALTIME void FramePlayer_OnTimTick(void)', player)
        self.assertIn('ERR:PLAYBACK_OVERRUN', player)


if __name__ == '__main__':
    unittest.main()
