#ifndef PAGING_STATUS_H
#define PAGING_STATUS_H

/**
 * @file paging_status.h
 * @brief Коды состояния публичного программного интерфейса.
 */

/**
 * @brief Коды состояния выполнения операций библиотеки.
 *
 * @details Значение PAGING_SUCCESS свидетельствует
 * об успешном выполнении операции.
 *
 * Остальные значения соответствуют ошибкам, возникшим
 * при проверке входных данных или выполнении моделирования.
 *
 * @see runFIFO
 * @see runLRU
 */
typedef enum PagingStatus {

    PAGING_SUCCESS = 0,
    ///< Успешное выполнение операции.

    PAGING_NULL_POINTER = 1,
    ///< Передан недопустимый нулевой указатель.

    PAGING_ZERO_MEMORY_FRAMES = 2,
    ///< Количество кадров памяти равно нулю.

    PAGING_MEMORY_LIMIT_EXCEEDED = 3,
    ///< Превышено максимально допустимое количество кадров.

    PAGING_QUERY_LIMIT_EXCEEDED = 4,
    ///< Превышена максимально допустимая длина очереди запросов.

    PAGING_EXCEEDED_MEMORY = 5,
    ///< Количество начальных страниц превышает вместимость памяти.

    PAGING_DUPLICATE_PAGES = 6,
    ///< Начальное состояние содержит повторяющиеся страницы.

    PAGING_ALLOCATION_ERROR = 7,
    ///< Ошибка выделения динамической памяти.

    PAGING_INTERNAL_ERROR = 8
    ///< Внутренняя ошибка при выполнении моделирования.

} PagingStatus;

#endif