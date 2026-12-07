#ifndef PAGING_API_H
#define PAGING_API_H

/**
 * @file paging_api.h
 * @brief Публичный программный интерфейс библиотеки
 * моделирования алгоритмов замещения страниц.
 *
 * @details Предоставляет функции моделирования алгоритмов
 * FIFO и LRU, а также функцию освобождения ресурсов,
 * выделенных в процессе моделирования.
 *
 * Интерфейс совместим с языками C и C++.
 */

#include "simulation_input.h"
#include "simulation_output.h"
#include "paging_export.h"
#include "paging_status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Выполняет моделирование алгоритма замещения страниц FIFO.
 *
 * @details Алгоритм FIFO (First In, First Out) осуществляет
 * замещение страниц в порядке их загрузки в память.
 * При отсутствии свободных кадров вытесняется страница,
 * загруженная раньше остальных.
 *
 * @param[in] inputData Указатель на структуру исходных данных.
 *
 * @param[out] result Указатель на переменную, предназначенную
 * для хранения адреса результирующей структуры.
 *
 * @pre Входные массивы должны оставаться действительными
 * на протяжении выполнения функции.
 *
 * @pre Переменная, адрес которой передаётся через result,
 * не должна содержать адрес неосвобождённого результата
 * предыдущего моделирования.
 *
 * @post При успешном выполнении *result содержит адрес
 * сформированной структуры SimulationOutput.
 *
 * @post При возврате кода ошибки *result равен NULL,
 * если параметр result не равен NULL.
 *
 * @return Код состояния, определённый перечислением PagingStatus.
 *
 * @retval PAGING_SUCCESS Успешное выполнение.
 * @retval PAGING_NULL_POINTER Некорректный нулевой указатель.
 * @retval PAGING_ZERO_MEMORY_FRAMES Нулевое количество кадров.
 * @retval PAGING_MEMORY_LIMIT_EXCEEDED Превышен лимит кадров.
 * @retval PAGING_QUERY_LIMIT_EXCEEDED Превышен лимит запросов.
 * @retval PAGING_EXCEEDED_MEMORY Начальное состояние памяти
 * превышает её вместимость.
 * @retval PAGING_DUPLICATE_PAGES Начальное состояние памяти
 * содержит повторяющиеся страницы.
 * @retval PAGING_ALLOCATION_ERROR Ошибка выделения памяти.
 * @retval PAGING_INTERNAL_ERROR Внутренняя ошибка библиотеки.
 *
 * @note Входные данные не изменяются.
 *
 * @note Результат моделирования не зависит от времени жизни
 * входных данных.
 *
 * @warning Полученный результат необходимо освобождать
 * исключительно посредством freeSimulationOutput().
 *
 * @see SimulationInput
 * @see SimulationOutput
 * @see PagingStatus
 * @see freeSimulationOutput
 */
PAGING_API int runFIFO(
    const SimulationInput* inputData,
    SimulationOutput** result
);

/**
 * @brief Выполняет моделирование алгоритма замещения страниц LRU.
 *
 * @details Алгоритм LRU (Least Recently Used) осуществляет
 * замещение страниц на основании давности их использования.
 * При отсутствии свободных кадров вытесняется страница,
 * к которой дольше всего не выполнялось обращение.
 *
 * @copydetails runFIFO
 */
PAGING_API int runLRU(
    const SimulationInput* inputData,
    SimulationOutput** result
);

/**
 * @brief Освобождает ресурсы, выделенные при моделировании.
 *
 * @details Освобождает массивы состояний памяти,
 * массив записей истории моделирования и непосредственно
 * структуру SimulationOutput.
 *
 * @param[in] result Указатель на результат, ранее полученный
 * посредством runFIFO() или runLRU(), либо NULL.
 *
 * @note Передача NULL является допустимой операцией.
 *
 * @warning После выполнения функции результирующая структура
 * и все связанные с ней массивы становятся недействительными.
 *
 * @warning Повторное освобождение одного и того же результата
 * недопустимо.
 *
 * @note Функция не изменяет значение указателя
 * в вызывающем коде.
 *
 * @see SimulationOutput
 */
PAGING_API void freeSimulationOutput(
    SimulationOutput* result
);

#ifdef __cplusplus
}
#endif

#endif