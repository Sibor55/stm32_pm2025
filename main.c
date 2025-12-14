#include <stdint.h>
#include <stm32f10x.h>

// Структура для частот
typedef struct
{
	uint32_t delay;
	int index;
} frequency_t;

// Таблица частот (задержки в тактах)
const frequency_t frequencies[] = {
	{64000000, -6},
	{32000000, -5},
	{16000000, -4},
	{8000000, -3},
	{4000000, -2},
	{2000000, -1},
	{1000000, 0},
	{500000, 1},
	{250000, 2},
	{125000, 3},
	{62500, 4},
	{31250, 5},
	{15625, 6}};

const int NUM_FREQUENCIES = 13;
int current_freq_index = 6; // Начальная частота 1 Гц
int frequency_changed = 0;	// Флаг смены частоты

// Простая функция задержки
void delay(uint32_t ticks)
{
	for (volatile uint32_t i = 0; i < ticks; i++)
	{
		__NOP();
	}
}

// Настройка светодиода на PC13
void init_led(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
	GPIOC->CRH &= ~GPIO_CRH_CNF13;
	GPIOC->CRH |= GPIO_CRH_MODE13_0; // Режим вывода
}

// Настройка кнопок на PB0 (увеличить) и PB1 (уменьшить)
void init_buttons(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
	GPIOB->CRL &= ~(GPIO_CRL_CNF0 | GPIO_CRL_CNF1);
	GPIOB->CRL |= (GPIO_CRL_CNF0_1 | GPIO_CRL_CNF1_1); // Вход с подтяжкой
	GPIOB->BSRR = GPIO_BSRR_BS0 | GPIO_BSRR_BS1;	   // Активировать подтяжку
}

// Обработка нажатий кнопок
void handle_buttons(void)
{
	if (!(GPIOB->IDR & GPIO_IDR_IDR0))
	{ // Кнопка PB0
		if (current_freq_index < NUM_FREQUENCIES - 1)
		{
			current_freq_index++;
			frequency_changed = 1;
		}
		while (!(GPIOB->IDR & GPIO_IDR_IDR0))
		{
			delay(10000);
		}
		return;
	}

	if (!(GPIOB->IDR & GPIO_IDR_IDR1))
	{ // Кнопка PB1
		if (current_freq_index > 0)
		{
			current_freq_index--;
			frequency_changed = 1;
		}
		while (!(GPIOB->IDR & GPIO_IDR_IDR1))
		{
			delay(10000);
		}
		return;
	}
}

// Настройка таймера TIM2 для генерации прерываний
void tim2_init(uint32_t half_period_ticks)
{
	RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
	TIM2->CR1 = 0;
	TIM2->PSC = 64 - 1;			   // Предделитель (1 МГц)
	TIM2->ARR = half_period_ticks; // Полупериод
	TIM2->EGR |= TIM_EGR_UG;	   // Обновить регистры
	TIM2->DIER |= TIM_DIER_UIE;	   // Разрешить прерывание
	NVIC_EnableIRQ(TIM2_IRQn);
	TIM2->CR1 |= TIM_CR1_CEN; // Запустить таймер
}

// Обновление периода таймера
void tim2_update_period(uint32_t half_period_ticks)
{
	TIM2->ARR = half_period_ticks;
	TIM2->EGR |= TIM_EGR_UG; // Принудительное обновление
}

// Обработчик прерывания таймера
void TIM2_IRQHandler(void)
{
	if (TIM2->SR & TIM_SR_UIF)
	{
		TIM2->SR &= ~TIM_SR_UIF;	  // Сброс флага
		GPIOC->ODR ^= GPIO_ODR_ODR13; // Переключение светодиода
	}
}

// Главная функция
int main(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_AFIOEN; // Включить альтернативные функции
	init_led();
	init_buttons();

	uint32_t start_delay = frequencies[current_freq_index].delay / 2;
	tim2_init(start_delay); // Инициализация таймера

	while (1)
	{
		handle_buttons(); // Проверка кнопок

		if (frequency_changed)
		{
			// Мигание 3 раза при смене частоты
			for (int i = 0; i < 3; i++)
			{
				GPIOC->ODR |= GPIO_ODR_ODR13;
				delay(100000);
				GPIOC->ODR &= ~GPIO_ODR_ODR13;
				delay(100000);
			}

			tim2_update_period(frequencies[current_freq_index].delay / 2);
			frequency_changed = 0;
		}

		__WFI(); // Режим ожидания прерывания
	}
}