/**
  ************************************* Copyright ****************************** 
  *
  *                 (C) Copyright 2022, LQH, China, GCU.
  *                                All Rights Reserved
  *                              
  *                                      By LQH
  *                       
  * FileName   : main.c   	
  * Author     : ����Ǳ��(snqx-lgh)			
  * Date       : 2022-07-03         
  * Description: CSDN��ҳ�� https://blog.csdn.net/wan1234512?type=blog
			     Gitee��ַ��https://gitee.com/snqx-lqh
  ******************************************************************************
  */
#include <reg52.h>
#include "main.h"

#include "seg.h"
#include "ds1302.h"

void Timer0Init(void);
void Timer1Init(void);
void segBuffChange(void);
void ClockChangeFunction(void);
void rtc_apply(void);

u8 showMode = 0;

/* 2x2 matrix keypad: rows = output, cols = input */
sbit ROW0 = P3^0;
sbit ROW1 = P3^1;
sbit COL0 = P3^2;
sbit COL1 = P3^3;

/* LED second hand (P2.0) and buzzer (P3.7), both active-low */
sbit SECOND_LED = P2^0;
sbit BUZZ       = P3^7;

u8 isKey0 = 0;
u8 isKey1 = 0;
u8 isKey2 = 0;
u8 isKey3 = 0;

/* key-set (time adjust) state */
u8 setMode = 0;       /* 0 = normal, 1 = adjusting */
u8 setPos  = 0;       /* 0 = hour/year, 1 = min/month, 2 = sec/day */
unsigned int blinkCnt = 0;
u8 blinkFlag = 0;

/* LED second-hand + buzzer timing (Timer0 tick = 5 ms) */
u16 tick5ms = 0;
u8  ledCnt = 0;      /* LED on counter */
unsigned int beepCnt = 0;  /* buzzer on counter, 16-bit for 400 ticks=2s */
u8  beepOn = 0;      /* 1 = drive square wave on buzzer */
u8  lastSec = 0xFF;
u8  beepEn = 1;      /* 1 = hourly chime enabled */

void main()
{
	ds1302init();
	Timer0Init();
	Timer1Init();
	while(1)
	{
		/* while adjusting, stop reading chip: PC time would overwrite our edits */
		if(setMode == 0)
			ds1302readtime();
		ClockChangeFunction();
	}
}

/**
  * @name    SegBuffChange
  * @brief   ������ʾ״̬�������޸����ڵ���ʾ����
  * @param   : [����/��] 
  * @retval  ����ֵ
  */
void SegBuffChange()
{
	if(showMode == 0)
	{
		segBuff[5] = second%10;
		segBuff[4] = second/10;
		segBuff[3] = minute%10;
		segBuff[2] = minute/10;
		segBuff[1] = hour%10;
		segBuff[0] = hour/10;
	}else if(showMode == 1)
	{
		segBuff[5] = day%10;
		segBuff[4] = day/10;
		segBuff[3] = month%10;
		segBuff[2] = month/10;
		segBuff[1] = year%10;
		segBuff[0] = year/10;
	}

	/* blink the field being adjusted (segCode[10] = blank) */
	if(setMode == 1)
	{
		blinkCnt++;
		if(blinkCnt >= 120)
		{
			blinkCnt = 0;
			blinkFlag = !blinkFlag;
		}
		if(blinkFlag)
		{
			if(setPos == 0){ segBuff[0] = 10; segBuff[1] = 10; }
			else if(setPos == 1){ segBuff[2] = 10; segBuff[3] = 10; }
			else if(setPos == 2){ segBuff[4] = 10; segBuff[5] = 10; }
		}
	}
}

/**
  * @name    KeyScan
  * @brief   ��������ʱ������״ֵ̬��1
  * @param   mode: 1 ���� 0 ������ 
  * @retval  ����ֵ
  */
void KeyScan(u8 mode)
{
    static u8 keyCount = 0;
    static u8 lastKey  = 0;
    static u8 keyLocked = 0;   /* 1 = already triggered, wait for release */
    u8 key = 0;

    /* --- scan 2x2 matrix --- */
    ROW0 = 0; ROW1 = 1;
    if(COL0 == 0)      key = 1;   /* K1: enter/exit adjust */
    else if(COL1 == 0) key = 2;   /* K2: toggle time/date */
    ROW0 = 1; ROW1 = 0;
    if(COL0 == 0)      key = 3;   /* K3: move cursor */
    else if(COL1 == 0) key = 4;   /* K4: increase */
    ROW0 = 1; ROW1 = 1;           /* restore rows */

    if(key == 0)
    {
        keyCount = 0;
        lastKey  = 0;
        keyLocked = 0;             /* released: allow next press */
        return;
    }
    if(keyLocked) return;          /* one action per press */
    if(key == lastKey)
    {
        keyCount++;
        if(keyCount > 2)           /* debounce ~15ms */
        {
            keyCount = 0;
            keyLocked = 1;         /* lock until key released */
            if(key == 1)      isKey0 = 1;
            else if(key == 2) isKey1 = 1;
            else if(key == 3) isKey2 = 1;
            else if(key == 4) isKey3 = 1;
        }
    }
    else
    {
        lastKey  = key;
        keyCount = 0;
    }
}

/**
  * @name    ClockChangeFunction
  * @brief   �������º��ִ�к���
  * @param   : [����/��] 
  * @retval  ����ֵ
  */
void ClockChangeFunction()
{
	if(isKey0 == 1)          /* enter / exit adjust mode */
	{
		isKey0 = 0;
		if(setMode == 0)
		{
			setMode = 1;
			setPos  = 0;
			blinkCnt = 0;
			blinkFlag = 0;
		}
		else
		{
			setMode = 0;
		}
	}else if(isKey1 == 1)    /* toggle time / date display (disabled while adjusting) */
	{
		isKey1 = 0;
		if(setMode == 0)
		{
			if(showMode == 0)
				showMode = 1;
			else if(showMode == 1)
				showMode = 0;
		}
	}else if(isKey2 == 1)    /* move cursor: field 0 -> 1 -> 2 -> 0 */
	{
		isKey2 = 0;
		if(setMode == 1)
		{
			setPos++;
			if(setPos > 2) setPos = 0;
		}
	}else if(isKey3 == 1)    /* increase selected field by 1 */
	{
		isKey3 = 0;
		if(setMode == 1)
		{
			if(showMode == 0)      /* time: hour / min / sec */
			{
				if(setPos == 0){ hour++;   if(hour   > 23) hour   = 0; }
				else if(setPos == 1){ minute++; if(minute > 59) minute = 0; }
				else if(setPos == 2){ second++; if(second > 59) second = 0; }
			}
			else                   /* date: year / month / day */
			{
				if(setPos == 0){ year++;  if(year  > 99) year  = 0; }
				else if(setPos == 1){ month++; if(month > 12) month = 1; }
				else if(setPos == 2){ day++;   if(day   > 31) day   = 1; }
			}
			rtc_apply();   /* write modified time back to DS1302 chip */
		}
	}
}

/* sync the displayed time into temp vars and write them into DS1302 */
void rtc_apply(void)
{
	secondTemp = second;
	minuteTemp = minute;
	hourTemp   = hour;
	dayTemp    = day;
	monthTemp  = month;
	weekTemp   = week;
	yearTemp   = year;
	ds1302writetime();
}

void Timer0Init(void) //5����@11.0592MHz
{
    TMOD = 0x01; //���ö�ʱ��ģʽ
    TL0 = 0x00;  //���ö�ʱ0��ʼֵ
    TH0 = 0xEE;  //���ö�ʱ0��ʼֵ
    TF0 = 0;     //���TF0��־
    TR0 = 1;     //��ʱ��0��ʼ��ʱ
    ET0 = 1;
    EA = 1;
}

void Timer0() interrupt 1
{
    TL0 = 0x00;
    TH0 = 0xEE;
	KeyScan(0);
	SegBuffChange();
	SegShow();

	/* ---- LED second hand + buzzer: sync LED to displayed second ---- */
	if(second != lastSec)   /* same "second" the digits show -> in sync */
	{
		lastSec = second;
		ledCnt = 20;            /* LED on 100ms at each digit tick */
		if(beepEn && minute == 0 && second == 0)
			beepCnt = 400;      /* hourly chime: 400 x 5ms = 2s */
	}
	if(ledCnt > 0)  { ledCnt--;  SECOND_LED = 1; } else SECOND_LED = 0;
	if(beepCnt > 0) { beepCnt--; beepOn = 1; }     else { beepOn = 0; BUZZ = 1; }
}

/* Timer1 mode2: 8-bit auto-reload, ~250us half-period @11.0592MHz -> 2kHz square wave */
void Timer1Init(void)
{
    TMOD |= 0x20;    /* Timer1 mode 2 */
    TH1 = 0x1A;
    TL1 = 0x1A;
    ET1 = 1;
    TR1 = 1;
}

void Timer1() interrupt 3
{
    if(beepOn) BUZZ = !BUZZ;   /* toggle -> square wave drives SOUNDER */
    else       BUZZ = 1;       /* idle high, silent */
}
