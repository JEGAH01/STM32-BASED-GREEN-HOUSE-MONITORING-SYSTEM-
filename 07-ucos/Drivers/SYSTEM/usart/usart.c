/**
 ****************************************************************************************************
 * @file        usart.c
 * @author      ÕýµãÔ­×ÓÍÅ¶Ó(ALIENTEK)
 * @version     V1.1
 * @date        2023-06-05
 * @brief       ´®¿Ú³õÊ¼»¯´úÂë(Ò»°ãÊÇ´®¿Ú1)£¬Ö§³Öprintf
 * @license     Copyright (c) 2020-2032, ¹ãÖÝÊÐÐÇÒíµç×Ó¿Æ¼¼ÓÐÏÞ¹«Ë¾
 ****************************************************************************************************
 * @attention
 *
 * ÊµÑéÆ½Ì¨:ÕýµãÔ­×Ó STM32F103¿ª·¢°å
 * ÔÚÏßÊÓÆµ:www.yuanzige.com
 * ¼¼ÊõÂÛÌ³:www.openedv.com
 * ¹«Ë¾ÍøÖ·:www.alientek.com
 * ¹ºÂòµØÖ·:openedv.taobao.com
 *
 * ÐÞ¸ÄËµÃ÷
 * V1.0 20211103
 * µÚÒ»´Î·¢²¼
 * V1.1 20230605
 * É¾³ýUSART_UX_IRQHandler()º¯ÊýµÄ³¬Ê±´¦ÀíºÍÐÞ¸ÄHAL_UART_RxCpltCallback()
 *
 ****************************************************************************************************
 */

#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/usart/usart.h"


/* Èç¹ûÊ¹ÓÃos,Ôò°üÀ¨ÏÂÃæµÄÍ·ÎÄ¼þ¼´¿É. */
#if SYS_SUPPORT_OS
#include "os.h" /* os Ê¹ÓÃ */
#endif

/******************************************************************************************/
/* ¼ÓÈëÒÔÏÂ´úÂë, Ö§³Öprintfº¯Êý, ¶ø²»ÐèÒªÑ¡Ôñuse MicroLIB */

#if 1

#if (__ARMCC_VERSION >= 6010050)            /* Ê¹ÓÃAC6±àÒëÆ÷Ê± */
__asm(".global __use_no_semihosting\n\t");  /* ÉùÃ÷²»Ê¹ÓÃ°ëÖ÷»úÄ£Ê½ */
__asm(".global __ARM_use_no_argv \n\t");    /* AC6ÏÂÐèÒªÉùÃ÷mainº¯ÊýÎªÎÞ²ÎÊý¸ñÊ½£¬·ñÔò²¿·ÖÀý³Ì¿ÉÄÜ³öÏÖ°ëÖ÷»úÄ£Ê½ */

#else
/* Ê¹ÓÃAC5±àÒëÆ÷Ê±, ÒªÔÚÕâÀï¶¨Òå__FILE ºÍ ²»Ê¹ÓÃ°ëÖ÷»úÄ£Ê½ */
#pragma import(__use_no_semihosting)

struct __FILE
{
    int handle;
    /* Whatever you require here. If the only file you are using is */
    /* standard output using printf() for debugging, no file handling */
    /* is required. */
};

#endif

/* ²»Ê¹ÓÃ°ëÖ÷»úÄ£Ê½£¬ÖÁÉÙÐèÒªÖØ¶¨Òå_ttywrch\_sys_exit\_sys_command_stringº¯Êý,ÒÔÍ¬Ê±¼æÈÝAC6ºÍAC5Ä£Ê½ */
int _ttywrch(int ch)
{
    ch = ch;
    return ch;
}

/* ¶¨Òå_sys_exit()ÒÔ±ÜÃâÊ¹ÓÃ°ëÖ÷»úÄ£Ê½ */
void _sys_exit(int x)
{
    x = x;
}

char *_sys_command_string(char *cmd, int len)
{
    return NULL;
}


/* FILE ÔÚ stdio.hÀïÃæ¶¨Òå. */
FILE __stdout;

/* MDKÏÂÐèÒªÖØ¶¨Òåfputcº¯Êý, printfº¯Êý×îÖÕ»áÍ¨¹ýµ÷ÓÃfputcÊä³ö×Ö·û´®µ½´®¿Ú */
int fputc(int ch, FILE *f)
{
    while ((USART_UX->SR & 0X40) == 0);     /* µÈ´ýÉÏÒ»¸ö×Ö·û·¢ËÍÍê³É */

    USART_UX->DR = (uint8_t)ch;             /* ½«Òª·¢ËÍµÄ×Ö·û ch Ð´Èëµ½DR¼Ä´æÆ÷ */
    return ch;
}
#endif
/******************************************************************************************/

#if USART_EN_RX /*Èç¹ûÊ¹ÄÜÁË½ÓÊÕ*/

/* ½ÓÊÕ»º³å, ×î´óUSART_REC_LEN¸ö×Ö½Ú. */
uint8_t g_usart_rx_buf[USART_REC_LEN];

/*  ½ÓÊÕ×´Ì¬
 *  bit15£¬      ½ÓÊÕÍê³É±êÖ¾
 *  bit14£¬      ½ÓÊÕµ½0x0d
 *  bit13~0£¬    ½ÓÊÕµ½µÄÓÐÐ§×Ö½ÚÊýÄ¿
*/
uint16_t g_usart_rx_sta = 0;

uint8_t g_rx_buffer[RXBUFFERSIZE];  /* HAL¿âÊ¹ÓÃµÄ´®¿Ú½ÓÊÕ»º³å */

UART_HandleTypeDef g_uart1_handle;  /* UART¾ä±ú */

/**
 * @brief       ´®¿ÚX³õÊ¼»¯º¯Êý
 * @param       baudrate: ²¨ÌØÂÊ, ¸ù¾Ý×Ô¼ºÐèÒªÉèÖÃ²¨ÌØÂÊÖµ
 * @note        ×¢Òâ: ±ØÐëÉèÖÃÕýÈ·µÄÊ±ÖÓÔ´, ·ñÔò´®¿Ú²¨ÌØÂÊ¾Í»áÉèÖÃÒì³£.
 *              ÕâÀïµÄUSARTµÄÊ±ÖÓÔ´ÔÚsys_stm32_clock_init()º¯ÊýÖÐÒÑ¾­ÉèÖÃ¹ýÁË.
 * @retval      ÎÞ
 */
void usart_init(uint32_t baudrate)
{
    /*UART ³õÊ¼»¯ÉèÖÃ*/
    g_uart1_handle.Instance = USART_UX;                                       /* USART_UX */
    g_uart1_handle.Init.BaudRate = baudrate;                                  /* ²¨ÌØÂÊ */
    g_uart1_handle.Init.WordLength = UART_WORDLENGTH_8B;                      /* ×Ö³¤Îª8Î»Êý¾Ý¸ñÊ½ */
    g_uart1_handle.Init.StopBits = UART_STOPBITS_1;                           /* Ò»¸öÍ£Ö¹Î» */
    g_uart1_handle.Init.Parity = UART_PARITY_NONE;                            /* ÎÞÆæÅ¼Ð£ÑéÎ» */
    g_uart1_handle.Init.HwFlowCtl = UART_HWCONTROL_NONE;                      /* ÎÞÓ²¼þÁ÷¿Ø */
    g_uart1_handle.Init.Mode = UART_MODE_TX_RX;                               /* ÊÕ·¢Ä£Ê½ */
    HAL_UART_Init(&g_uart1_handle);                                           /* HAL_UART_Init()»áÊ¹ÄÜUART1 */

    /* ¸Ãº¯Êý»á¿ªÆô½ÓÊÕÖÐ¶Ï£º±êÖ¾Î»UART_IT_RXNE£¬²¢ÇÒÉèÖÃ½ÓÊÕ»º³åÒÔ¼°½ÓÊÕ»º³å½ÓÊÕ×î´óÊý¾ÝÁ¿ */
    HAL_UART_Receive_IT(&g_uart1_handle, (uint8_t *)g_rx_buffer, RXBUFFERSIZE); 
}

/**
 * @brief       UARTµ×²ã³õÊ¼»¯º¯Êý
 * @param       huart: UART¾ä±úÀàÐÍÖ¸Õë
 * @note        ´Ëº¯Êý»á±»HAL_UART_Init()µ÷ÓÃ
 *              Íê³ÉÊ±ÖÓÊ¹ÄÜ£¬Òý½ÅÅäÖÃ£¬ÖÐ¶ÏÅäÖÃ
 * @retval      ÎÞ
 */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio_init_struct;

    if (huart->Instance == USART_UX)                            /* Èç¹ûÊÇ´®¿Ú1£¬½øÐÐ´®¿Ú1 MSP³õÊ¼»¯ */
    {
        USART_TX_GPIO_CLK_ENABLE();                             /* Ê¹ÄÜ´®¿ÚTX½ÅÊ±ÖÓ */
        USART_RX_GPIO_CLK_ENABLE();                             /* Ê¹ÄÜ´®¿ÚRX½ÅÊ±ÖÓ */
        USART_UX_CLK_ENABLE();                                  /* Ê¹ÄÜ´®¿ÚÊ±ÖÓ */

        gpio_init_struct.Pin = USART_TX_GPIO_PIN;               /* ´®¿Ú·¢ËÍÒý½ÅºÅ */
        gpio_init_struct.Mode = GPIO_MODE_AF_PP;                /* ¸´ÓÃÍÆÍìÊä³ö */
        gpio_init_struct.Pull = GPIO_PULLUP;                    /* ÉÏÀ­ */
        gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;          /* IOËÙ¶ÈÉèÖÃÎª¸ßËÙ */
        HAL_GPIO_Init(USART_TX_GPIO_PORT, &gpio_init_struct);
                
        gpio_init_struct.Pin = USART_RX_GPIO_PIN;               /* ´®¿ÚRX½Å Ä£Ê½ÉèÖÃ */
        gpio_init_struct.Mode = GPIO_MODE_AF_INPUT;    
        HAL_GPIO_Init(USART_RX_GPIO_PORT, &gpio_init_struct);   /* ´®¿ÚRX½Å ±ØÐëÉèÖÃ³ÉÊäÈëÄ£Ê½ */
        
#if USART_EN_RX
        HAL_NVIC_EnableIRQ(USART_UX_IRQn);                      /* Ê¹ÄÜUSART1ÖÐ¶ÏÍ¨µÀ */
        HAL_NVIC_SetPriority(USART_UX_IRQn, 3, 3);              /* ×é2£¬×îµÍÓÅÏÈ¼¶:ÇÀÕ¼ÓÅÏÈ¼¶3£¬×ÓÓÅÏÈ¼¶3 */
#endif
    }
}

/**
 * @brief       ´®¿ÚÊý¾Ý½ÓÊÕ»Øµ÷º¯Êý
                Êý¾Ý´¦ÀíÔÚÕâÀï½øÐÐ
 * @param       huart:´®¿Ú¾ä±ú
 * @retval      ÎÞ
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART_UX)                    /* Èç¹ûÊÇ´®¿Ú1 */
    {
        if ((g_usart_rx_sta & 0x8000) == 0)             /* ½ÓÊÕÎ´Íê³É */
        {
            if (g_usart_rx_sta & 0x4000)                /* ½ÓÊÕµ½ÁË0x0d£¨¼´»Ø³µ¼ü£© */
            {
                if (g_rx_buffer[0] != 0x0a)             /* ½ÓÊÕµ½µÄ²»ÊÇ0x0a£¨¼´²»ÊÇ»»ÐÐ¼ü£© */
                {
                    g_usart_rx_sta = 0;                 /* ½ÓÊÕ´íÎó,ÖØÐÂ¿ªÊ¼ */
                }
                else                                    /* ½ÓÊÕµ½µÄÊÇ0x0a£¨¼´»»ÐÐ¼ü£© */
                {
                    g_usart_rx_sta |= 0x8000;           /* ½ÓÊÕÍê³ÉÁË */
                }
            }
            else                                        /* »¹Ã»ÊÕµ½0X0d£¨¼´»Ø³µ¼ü£© */
            {
                if (g_rx_buffer[0] == 0x0d)
                    g_usart_rx_sta |= 0x4000;
                else
                {
                    g_usart_rx_buf[g_usart_rx_sta & 0X3FFF] = g_rx_buffer[0];
                    g_usart_rx_sta++;

                    if (g_usart_rx_sta > (USART_REC_LEN - 1))
                    {
                        g_usart_rx_sta = 0;             /* ½ÓÊÕÊý¾Ý´íÎó,ÖØÐÂ¿ªÊ¼½ÓÊÕ */
                    }
                }
            }
        }

        HAL_UART_Receive_IT(&g_uart1_handle, (uint8_t *)g_rx_buffer, RXBUFFERSIZE);
    }
}

/**
 * @brief       ´®¿Ú1ÖÐ¶Ï·þÎñº¯Êý
 * @param       ÎÞ
 * @retval      Î
 */
void USART_UX_IRQHandler(void)
{
#if SYS_SUPPORT_OS                          /* Ê¹ÓÃOS */
    OSIntEnter();    
#endif

    HAL_UART_IRQHandler(&g_uart1_handle);   /* µ÷ÓÃHAL¿âÖÐ¶Ï´¦Àí¹«ÓÃº¯Êý */

#if SYS_SUPPORT_OS                          /* Ê¹ÓÃOS */
    OSIntExit();
#endif

}


// Add this entire function to the end of usart.c


/**
 * @brief      Checks if a character has been received and returns it.
 * @param[out] c: Pointer to a char to store the received character.
 * @retval     1 if a character was received, 0 otherwise.
 */
uint8_t usart_get_char(char *c)
{
    // Check the reception complete flag in the status variable
    if (g_usart_rx_sta & 0x8000)
    {
        // Use the correct variable name: g_usart_rx_buf
        *c = g_usart_rx_buf[0];
        
        // Use the correct variable name: g_usart_rx_sta
        g_usart_rx_sta = 0; // Reset the reception flag
        
        return 1; // Return 1 to indicate success
    }
    
    return 0; // Return 0 if no character is available
}

#endif

