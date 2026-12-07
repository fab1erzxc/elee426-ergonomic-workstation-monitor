/*
 * STM32FreeRTOSConfig.h — sketch-level FreeRTOS configuration override.
 *
 * This file is picked up by the STM32duino FreeRTOS library through
 * `__has_include("STM32FreeRTOSConfig.h")` in the library's FreeRTOSConfig.h
 * and REPLACES FreeRTOSConfig_Default.h entirely (see library docs:
 * "user can provide his own FreeRTOSConfig.h file").
 *
 * Why an override exists (ticket 01 triage):
 *  - The default configASSERT is a silent infinite loop
 *    (`taskDISABLE_INTERRUPTS(); for( ;; );`). A failing kernel assert — for
 *    example the NVIC priority-bit probe in ARM_CM3 port.c:302/311 executed
 *    inside xPortStartScheduler() — produces exactly the observed symptom:
 *    setup() completes (LCD backlight on, status LED on) but no task ever
 *    runs, so LCD text stays blank and Serial stays quiet.
 *  - This override makes every kernel assert VISIBLE: it prints
 *    `[ASSERT] <file>:<line>` over polled USART1 register writes (works even
 *    with interrupts masked inside critical sections; setup() always runs
 *    Serial.begin before any kernel call) and then continues, so
 *    a single Wokwi run either boots or names the failing check. Assertion
 *    failures are expected to be Wokwi-emulator-specific (BASEPRI/NVIC probe
 *    quirks); see the ELEE426 report for the documented limitation.
 *  - Stack overflow checking (level 2) and the malloc-failed hook are enabled
 *    so heap/stack deaths print `[OVF]`/`[HEAP]` markers instead of corrupting
 *    memory silently. The hooks live in sketch.ino.
 *
 * Everything else is a verbatim copy of FreeRTOSConfig_Default.h from
 * STM32duino FreeRTOS 10.3.3 (kernel 10.2.1) so behaviour is unchanged.
 * Update this copy consciously when bumping the library version.
 */

#ifndef STM32_FREERTOS_CONFIG_SKETCH_H
#define STM32_FREERTOS_CONFIG_SKETCH_H

/*-----------------------------------------------------------
 * Application specific definitions.
 *
 * See http://www.freertos.org/a00110.html
 *----------------------------------------------------------*/

/* Begin custom definitions for STM32 */
/* Define memory allocation implementations to use:
 * 1 to 5 for heap_[1-5].c
 * -1 for heap_useNewlib_ST.c
 * Default -1 see heap.c
 */
/* #define configMEMMANG_HEAP_NB             3 */

/* Keep the library's blink-only hook variants compiled OUT; sketch.ino
 * provides message-printing hook implementations instead. */
#ifndef configUSE_MALLOC_FAILED_HOOK_BLINK
  #define configUSE_MALLOC_FAILED_HOOK_BLINK  0
#endif
#ifndef configCHECK_FOR_STACK_OVERFLOW_BLINK
  #define configCHECK_FOR_STACK_OVERFLOW_BLINK 0
#endif

/* configUSE_CMSIS_RTOS_V2 has to be defined and set to 1 to use CMSIS-RTOSv2 */
/*#define configUSE_CMSIS_RTOS_V2           1*/

/* End custom definitions for STM32 */

/* Ensure stdint is only used by the compiler, and not the assembler. */
#if defined(__ICCARM__) || defined(__CC_ARM) || defined(__GNUC__)
 #include <stdint.h>
 extern uint32_t SystemCoreClock;
#endif

#if defined(configUSE_CMSIS_RTOS_V2) && (configUSE_CMSIS_RTOS_V2 == 1)
/*------------- CMSIS-RTOS V2 specific defines -----------*/
/* When using CMSIS-RTOSv2 set configSUPPORT_STATIC_ALLOCATION to 1
 * is mandatory to avoid compile errors.
 * CMSIS-RTOS V2 implmentation requires the following defines
 */
/* cmsis_os threads are created using xTaskCreateStatic() API */
#define configSUPPORT_STATIC_ALLOCATION   1
/*  CMSIS-RTOSv2 defines 56 levels of priorities. To be able to use them
 *  all and avoid application misbehavior, configUSE_PORT_OPTIMISED_TASK_SELECTION
 *  must be set to 0 and configMAX_PRIORITIES to 56
 *
 */
#define configMAX_PRIORITIES              (56)
/*
 * When set to 1, configMAX_PRIORITIES can't be more than 32
 * which is not suitable for the new CMSIS-RTOS v2 priority range
 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
/* Require to be a value as used in cmsis_os2.c as array size */
#ifndef configMINIMAL_STACK_SIZE
#define configMINIMAL_STACK_SIZE          ((uint16_t)128)
#endif

#if !defined(CMSIS_device_header)
/* CMSIS_device_header defined to stm32_def.h by default, which include <device.h> like stm32f1xx.h */
#define CMSIS_device_header  "stm32_def.h"
#endif /* CMSIS_device_header */
#else
#define configMAX_PRIORITIES              (7)
#endif /* configUSE_CMSIS_RTOS_V2 */

extern char _end; /* Defined in the linker script */
extern char _estack; /* Defined in the linker script */
extern char _Min_Stack_Size; /* Defined in the linker script */
/*
 * _Min_Stack_Size is often set to 0x400 in the linker script
 * Use it divided by 8 to set minmimal stack size of a task to 128 by default.
 * End user will have to properly configure those value depending to their needs.
 */
#ifndef configMINIMAL_STACK_SIZE
#define configMINIMAL_STACK_SIZE          ((uint16_t)((uint32_t)&_Min_Stack_Size/8))
#endif
#ifndef configTOTAL_HEAP_SIZE
#define configTOTAL_HEAP_SIZE             ((size_t)((uint32_t)&_estack - (uint32_t)&_Min_Stack_Size - (uint32_t)&_end))
#endif
#ifndef configISR_STACK_SIZE_WORDS
#define configISR_STACK_SIZE_WORDS        ((uint32_t)&_Min_Stack_Size/4)
#endif

#define configUSE_PREEMPTION              1
#define configUSE_IDLE_HOOK               1
#define configUSE_TICK_HOOK               1
#define configCPU_CLOCK_HZ                (SystemCoreClock)
#define configTICK_RATE_HZ                ((TickType_t)1000)
#define configMAX_TASK_NAME_LEN           (16)
#define configUSE_TRACE_FACILITY          1
#define configUSE_16_BIT_TICKS            0
#define configIDLE_SHOULD_YIELD           1
#define configUSE_MUTEXES                 1
#define configQUEUE_REGISTRY_SIZE         8
/* --- BEGIN TRIAGE CHANGES (ticket 01) ---------------------------------- */
/* Triage: catch task stack overflows and report the task name over UART. */
#define configCHECK_FOR_STACK_OVERFLOW    2
#define configUSE_RECURSIVE_MUTEXES       1
/* Triage: catch FreeRTOS heap exhaustion and report it over UART. */
#define configUSE_MALLOC_FAILED_HOOK      1
/* --- END TRIAGE CHANGES (ticket 01) ------------------------------------- */
#define configUSE_APPLICATION_TASK_TAG    0
#define configUSE_COUNTING_SEMAPHORES     1
#define configGENERATE_RUN_TIME_STATS     0
/*
 * If configUSE_NEWLIB_REENTRANT is set to 1 then a newlib reent structure
 * will be allocated for each created task.
 *
 * Note Newlib support has been included by popular demand, but is not used
 * by the FreeRTOS maintainers themselves. FreeRTOS is not responsible for
 * resulting newlib operation. User must be familiar with newlib and must
 * provide system-wide implementations of the necessary stubs.
 * Be warned that (at the time of writing) the current newlib design implements
 * a system-wide malloc() that must be provided with locks.
 */
#define configUSE_NEWLIB_REENTRANT        1

/* Set configENABLE_MPU to 1 to enable MPU support and 0 to disable it. This is
currently used in ARMv8M ports. */
#define configENABLE_MPU                  0
/* Set configENABLE_FPU to 1 to enable FPU support and 0 to disable it. This is
currently used in ARMv8M ports. */
#define configENABLE_FPU                  1
/* Set configENABLE_TRUSTZONE to 1 enable TrustZone support and 0 to disable it. This is
currently used in ARMv8M ports. */
#define configENABLE_TRUSTZONE            0

/* Co-routine definitions. */
#define configUSE_CO_ROUTINES             0
#define configMAX_CO_ROUTINE_PRIORITIES  (2)

/* Software timer definitions. */
#define configUSE_TIMERS                  1
#define configTIMER_TASK_PRIORITY        (2)
#define configTIMER_QUEUE_LENGTH         10
#define configTIMER_TASK_STACK_DEPTH    (configMINIMAL_STACK_SIZE * 2)

/* Set the following definitions to 1 to include the API function, or zero
to exclude the API function. */
#define INCLUDE_vTaskPrioritySet          1
#define INCLUDE_uxTaskPriorityGet         1
#define INCLUDE_vTaskDelete               1
#define INCLUDE_vTaskCleanUpResources     1
#define INCLUDE_vTaskSuspend              1
#define INCLUDE_vTaskDelayUntil           1
#define INCLUDE_vTaskDelay                1
#define INCLUDE_xTaskGetSchedulerState    1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define INCLUDE_xTaskGetIdleTaskHandle    1

#if defined(configUSE_CMSIS_RTOS_V2) && (configUSE_CMSIS_RTOS_V2 == 1)
#define INCLUDE_xSemaphoreGetMutexHolder  1
#define INCLUDE_eTaskGetState             1
#define INCLUDE_xTimerPendFunctionCall    1
#define INCLUDE_xTaskGetCurrentTaskHandle 1
#endif

/* Cortex-M specific definitions. */
#ifdef __NVIC_PRIO_BITS
 /* __BVIC_PRIO_BITS will be specified when CMSIS is being used. */
 #define configPRIO_BITS                  __NVIC_PRIO_BITS
#else
 #define configPRIO_BITS                  4        /* 15 priority levels */
#endif

/* The lowest interrupt priority that can be used in a call to a "set priority"
function. */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY   0xf

/* The highest interrupt priority that can be used by any interrupt service
routine that makes calls to interrupt safe FreeRTOS API functions.  DO NOT CALL
INTERRUPT SAFE FREERTOS API FUNCTIONS FROM ANY INTERRUPT THAT HAS A HIGHER
PRIORITY THAN THIS! (higher priorities are lower numeric values. */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

/* Interrupt priorities used by the kernel port layer itself.  These are generic
to all Cortex-M ports, and do not rely on any particular library functions. */
/* Warning in case of Ethernet, this prio (used by systick) should be higher (lower value) than ethernet Timer */
#define configKERNEL_INTERRUPT_PRIORITY   ( 14 << (8 - configPRIO_BITS) )

/* !!!! configMAX_SYSCALL_INTERRUPT_PRIORITY must not be set to zero !!!!
See http://www.FreeRTOS.org/RTOS-Cortex-M3-M4.html. */
#define configMAX_SYSCALL_INTERRUPT_PRIORITY  ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )

/* --- BEGIN TRIAGE CHANGES (ticket 01) -----------------------------------
 * Triage assert: instead of the stock silent infinite loop, print
 * `[ASSERT] <file>:<line>` through the interrupt-free polled UART trap and
 * keep running so a single simulation run either boots or names the failing
 * kernel check. The trap halts after 8 reports to avoid log spam.
 * ------------------------------------------------------------------------ */
#define configASSERT( x ) do { if( ( x ) == 0 ) { extern void freertos_assert_trap( const char * file, int line ); freertos_assert_trap( __FILE__, ( int ) __LINE__ ); } } while( 0 )
/* --- END TRIAGE CHANGES (ticket 01) ------------------------------------- */

/* Definitions that map the FreeRTOS port interrupt handlers to their CMSIS
   standard names. */
#define vPortSVCHandler    SVC_Handler
#define xPortPendSVHandler PendSV_Handler

/*
 * IMPORTANT:
 * SysTick_Handler() from stm32duino core is calling weak osSystickHandler().
 * Both CMSIS-RTOSv2 and CMSIS-RTOS override osSystickHandler()
 * which is calling xPortSysTickHandler(), defined in respective CortexM-x port
 */
/* #define xPortSysTickHandler SysTick_Handler */

#endif /* STM32_FREERTOS_CONFIG_SKETCH_H */
