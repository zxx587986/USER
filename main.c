#include "delay.h"
#include "sys.h"
#include "OLED.h"
#include "dht11.h"
#include "esp8266.h"
#include "Timer.h"
#include "Key.h"
#include "stmflash.h"
#include "Usart.h" 
#include "control.h"
#include "adc.h"
#include "HC_SR505.h"
#include "PWM.h" 
#include "MyRTC.h"
#include "su_03t.h" 
//C库
#include <string.h>
#include "stdio.h"
#include "math.h"

//自定义函数
void show_title(void);
void show_mode(void);
void show_wendu_shidu(void);
u16 Light_Check(void);
void page1(void);
void page2(void);
void page3(void);

//页面变量
u8 mode=2;      //自动模式=1，手动模式=2
int page=1;    //界面选择
int page1_index = 1;   //界面1切换选择
int page2_index = 1;   //界面2切换选择
int page3_index = 1;   //界面3切换选择
//阈值
struct Set_data
{
  u16 temp_h;
  u16 temp_l;
  u16 humi_l;
  u16 light;
};

struct Set_data set_data={30,24,40,50};//初始化阈值

//按键相关的变量
u8 key_num=0;

//wifi变量
char TIMER_IT=0,WiFiInit_time,Flagout=1;

//oled相关变量
u8 oled_Fill_flag=1;//OLED清屏标志
char oled_str[100];//OLED显示缓存
char date[200];//esp8266发送缓存
u8 buff[30];//参数显示缓存数组

//定时中断数数
int NUM = 0;
int beep_flag = 0;
int beep_NUM = 0;

//dht11添加变量
DHT11_Data_TypeDef DHT11_Data;

//wifi接收变量存储
extern unsigned char esp8266_buf[buf_len];

//光敏监测
u16 light = 0;

int REN_value;

int brightness_ccr = 0;
int color_temp_ccr = 0;

int current_alarm = 0;

int main(void)
{
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);	//中断控制器分组设置
	Key_Init();
	OLED_Init();
	OLED_Clear(0);
	Timer_Init();
	Adc_Init();
	HC_SR505_Init();  //renti传感器初始化
	PWM_Init();
	LED_Adjust(brightness_ccr, color_temp_ccr); //第一项就是单纯的亮度，第二项数值越大越白
	MyRTC_Init();   
	SU_03T_Iint(9600);  //语音播报
	do
	{
			key_num=KEY_Scan(0);//按键扫描
			if(key_num==1)//需要联网
			{
					OLED_Clear(0);
					ESP8266_Init(115200);						  //串口2，驱动wifi模块用
					Timer_Init();
					break;
			}
			OLED_ShowCHinese(0, 0,1);//是
			OLED_ShowCHinese(18,0,2);//否
			OLED_ShowCHinese(36,0,3);//需
			OLED_ShowCHinese(52,0,4);//要
			OLED_ShowCHinese(68,0,5);//联
			OLED_ShowCHinese(84,0,6);//网
			OLED_ShowCHinese(100,0,7);//？ 
			
			OLED_ShowString(8,4,"1.",16);  
			OLED_ShowCHinese(24,4,1);//是
			OLED_ShowString(62,4,"2.",16);  
			OLED_ShowCHinese(78,4,2);//否
	}while(key_num!=2);  	
	OLED_Clear(0);

	/*写入内存数据*/
	//STMFLASH_Write(FLASH_SAVE_ADDR,  &set_data.light,1);
	//delay_ms(100);

	/*读出内存数据*/
	STMFLASH_Read(FLASH_SAVE_ADDR,  &set_data.light,1);
	delay_ms(100);
	
	while(1)
	{   
/*********************************数据处理区**************************************************/ 
		//读取 光照 数据
		light = Light_Check();  

		/*******************读取人体红外数据***************************************/
		REN_value=Get_HC_SR505_Value();
		
		//更新时间
		MyRTC_ReadTime();

		/*******************向巴法云发送数据***************************************/
		if(TIMER_IT && Flagout==0)
		{
				TIMER_IT=0;
				sprintf(date,"cmd=2&uid=%s&topic=data&msg=#%d#%d#%d#\r\n",\
				BEMFA_ID,
				light,REN_value,mode);
				ESP8266_SendData((unsigned char *)date);//ESP8266发送数据			
		}	 

/*********************************人机交互区**************************************************/      
		key_num=KEY_Scan(0);//按键扫描
		if(key_num==1)
		{
				page+=1;
				OLED_Clear(0);
				if(page == 4)   //根据最大界面进行设置
						page = 1;
		}

		if(page == 1)  //显示数据
		{   
				page1();					
		}

		if(page == 2)
		{   
				page2();	 
		}
		
		if(page == 3)
		{   
				page3();	 
		}
		
/*********************************控制区**************************************************/
		//app模式切换
		if(strstr((const char *)esp8266_buf,"SD")!=0 )   //切换时要关闭所有
		{ 
				mode=1;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		else if(strstr((const char *)esp8266_buf,"ZD")!=0 )
		{
				mode=2;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		} 
		else if(strstr((const char *)esp8266_buf,"DS")!=0 )
		{
				mode=3;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		} 
		else if(strstr((const char *)esp8266_buf,"FW")!=0 )
		{
				mode=4;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		else if(strstr((const char *)esp8266_buf,"STUDY")!=0 )
		{
			if(mode == 4)
			{
				page1_index = 1;
			}
		} 
		else if(strstr((const char *)esp8266_buf,"IDLE")!=0 )
		{
			if(mode == 4)
			{
				page1_index = 2;
			}
		} 
		else if(strstr((const char *)esp8266_buf,"ROMANCE")!=0 )
		{
			if(mode == 4)
			{
				page1_index = 3;
			}
		} 

		if(mode == 1)
		{
			LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		
		if(mode == 2)
		{
			if(REN_value==Have_body)  //
			{
				if(light <= set_data.light)
				{
					if(light < (set_data.light-30))
					{
						brightness_ccr = 80;
						color_temp_ccr = 100;
					}
					else if(light < (set_data.light-20))
					{
						brightness_ccr = 60;
						color_temp_ccr = 100;
					}
					else if(light < (set_data.light-10))
					{
						brightness_ccr = 40;
						color_temp_ccr = 100;
					}
					else if(light <= (set_data.light))
					{
						brightness_ccr = 20;
						color_temp_ccr = 100;
					}
				}
				else
				{
					brightness_ccr = 0;
					color_temp_ccr = 0;
				}
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}
			
			else if(REN_value==No_body)   
			{	
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}		
		}
		
		if(mode == 3)
		{
			int total_time = MyRTC_Time[3] * 60 + MyRTC_Time[4];
			int alarm1_time = Alarm1.hour * 60 +Alarm1.minute;
			int alarm2_time = Alarm2.hour * 60 +Alarm2.minute;
			if(total_time >= alarm1_time && total_time < alarm2_time)
			{
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}
			else
			{
				LED_Adjust(0,0);
			}
		}
		
		if(mode == 4)
		{
			if(page1_index == 1)
			{
				brightness_ccr = 80;
				color_temp_ccr = 90;
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}
			if(page1_index == 2)
			{
				brightness_ccr = 80;
				color_temp_ccr = 30;
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}
			if(page1_index == 3)
			{
				brightness_ccr = 30;
				color_temp_ccr = 30;
				LED_Adjust(brightness_ccr,color_temp_ccr);
			}
		}
		
		char *Alarm1_ptr = strstr((char *)esp8266_buf, "start");
		if (Alarm1_ptr != NULL && sscanf(Alarm1_ptr + 5, "=%hu:%hu", &Alarm1.hour,&Alarm1.minute) == 1) 
		{	
				ESP8266_Clear();
		}		
		char *Alarm2_ptr = strstr((char *)esp8266_buf, "end");
		if (Alarm2_ptr != NULL && sscanf(Alarm2_ptr + 3, "=%hu:%hu", &Alarm2.hour,&Alarm2.minute) == 1) 
		{	
				ESP8266_Clear();
		}
		char *ss_ptr = strstr((char *)esp8266_buf, "gz");
		if (ss_ptr != NULL && sscanf(ss_ptr + 2, "=%hu", &set_data.light) == 1) 
		{	
				ESP8266_Clear();
				if(set_data.light > 95)
					set_data.light = 95;
				if(set_data.light < 0)
					set_data.light = 0;
				/*写入内存数据*/
				STMFLASH_Write(FLASH_SAVE_ADDR,  &set_data.light,1);
		}
		if(mode == 1 || mode == 3)
		{
			char *bright_ptr = strstr((char *)esp8266_buf, "bright");
			if (bright_ptr != NULL && sscanf(bright_ptr + 6, "=%d", &brightness_ccr) == 1) 
			{	
				ESP8266_Clear();
				if(brightness_ccr > 100)
					brightness_ccr = 0;
				if(brightness_ccr < 0)
					brightness_ccr = 100;
			}		
			char *temp_ptr = strstr((char *)esp8266_buf, "temp");
			if (temp_ptr != NULL && sscanf(temp_ptr + 4, "=%d", &color_temp_ccr) == 1) 
			{	
				ESP8266_Clear();
				if(brightness_ccr > 100)
					brightness_ccr = 0;
				if(brightness_ccr < 0)
					brightness_ccr = 100;
			}	
		}
	}
}



void TIM2_IRQHandler(void)
{
	if (TIM_GetITStatus(TIM2, TIM_IT_Update) == SET)
	{
		TIMER_IT=1;
		TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
	}
}

void show_mode(void)
{   
	if(mode ==1)  //手动
	{
		OLED_ShowCHinese(0,	4, 36);//
		OLED_ShowCHinese(16,	4, 37);//
		OLED_ShowCHinese(32,	4, 50);//
		OLED_ShowCHinese(48,	4, 51);//
		sprintf(oled_str,"         ");
		OLED_ShowString (0,6,(u8 *)oled_str,16);
	}
	else if(mode ==2)//自动
	{
		 OLED_ShowCHinese(0,	4, 38);//
		OLED_ShowCHinese(16,	4, 39);//
		OLED_ShowCHinese(32,	4, 50);//
		OLED_ShowCHinese(48,	4, 51);//
		sprintf(oled_str,"         ");
		OLED_ShowString (0,6,(u8 *)oled_str,16);
	}
	else if(mode ==3) //定时
	{
		OLED_ShowCHinese(0,	4, 40);//
		OLED_ShowCHinese(16,	4, 41);//
		OLED_ShowCHinese(32,	4, 50);//
		OLED_ShowCHinese(48,	4, 51);//
		sprintf(oled_str,"         ");
		OLED_ShowString (0,6,(u8 *)oled_str,16);
	}
	else if(mode ==4)//氛围
	{
		OLED_ShowCHinese(0,	4, 42);//
		OLED_ShowCHinese(16,	4, 43);//
		OLED_ShowCHinese(32,	4, 50);//
		OLED_ShowCHinese(48,	4, 51);//
		if(page1_index == 1) //xuexi 
		{
			OLED_ShowCHinese(0,	6, 44);//
			OLED_ShowCHinese(16,	6, 45);//
			OLED_ShowCHinese(32,	6, 50);//
			OLED_ShowCHinese(48,	6, 51);//
		}
		if(page1_index == 2) //休闲
		{
			OLED_ShowCHinese(0,	6, 46);//
			OLED_ShowCHinese(16,	6, 47);//
			OLED_ShowCHinese(32,	6, 50);//
			OLED_ShowCHinese(48,	6, 51);//
		}
		if(page1_index == 3) //浪漫
		{
			OLED_ShowCHinese(0,	6, 48);//
			OLED_ShowCHinese(16,	6, 49);//
			OLED_ShowCHinese(32,	6, 50);//
			OLED_ShowCHinese(48,	6, 51);//
		}
	}
}

u16 Light_Check(void)
{
	u16 light;float light_AD;
	light_AD=4096-Get_Adc_Average(0,1);
	light=light_AD/4095*100;

	return light;
}

void show_light(void)
{
	OLED_ShowCHinese(0,	0, 22);//
	OLED_ShowCHinese(16,	0, 23);//
	OLED_ShowCHinese(32,	0, 24);//
	OLED_ShowCHinese(48,	0, 25);//
	sprintf(oled_str,":%d%% ",light);
	OLED_ShowString (64,0,(u8 *)oled_str,16);   
}

void page1(void)
{
	show_light();
	
	if(REN_value==Have_body)  //
	{
		OLED_ShowCHinese(0, 2,32);
		OLED_ShowCHinese(16,2,33);
		OLED_ShowChar(32,2,':',16);
		OLED_ShowCHinese(40,2,34);
	}
	else if(REN_value==No_body)   
	{	
		OLED_ShowCHinese(0, 2,32);
		OLED_ShowCHinese(16,2,33);
		OLED_ShowChar(32,2,':',16);		
		OLED_ShowCHinese(40,2,35);	
	}
	
	show_mode();	
	if(key_num == 2)  //切换手自动模式，同时要关闭所有的东西
	{
		if(mode == 1)
		{
				mode = 2;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		else if(mode == 2)
		{
				mode = 3;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		else if(mode == 3)
		{
				mode = 4;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
		else if(mode == 4)
		{
				mode = 1;
				brightness_ccr = 0;
				color_temp_ccr = 0;
				LED_Adjust(brightness_ccr, color_temp_ccr);
		}
	}
	if(key_num == 3)
	{
		if(mode == 4)
			page1_index++;
		if(page1_index > 3)
			page1_index = 1;
	}
}

void page2(void)
{
	//阈值设置
	OLED_ShowCHinese(16+15, 0,8);
	OLED_ShowCHinese(16+15+16,0,9);
	OLED_ShowCHinese(16+15+32,0,10);
	OLED_ShowCHinese(16+15+48,0,11);
	
	OLED_ShowCHinese(0, 2,22);
	OLED_ShowCHinese(16, 2,23);
	sprintf((char*)buff, ":%3d",set_data.light);
	OLED_ShowString(32,2,buff,16);
	
	OLED_ShowCHinese(0, 4,22);
	OLED_ShowCHinese(16, 4,52);
	sprintf((char*)buff, ":%3d",brightness_ccr);
	OLED_ShowString(32,4,buff,16);
	//
	OLED_ShowCHinese(0, 6,53);
	OLED_ShowCHinese(16, 6,12);
	sprintf((char*)buff, ":%3d",color_temp_ccr);
	OLED_ShowString(32,6,buff,16);
	if(key_num == 2)
	{
			page2_index +=1;
			if(page2_index ==4)   //根据需要设置的阈值个数进行配置
					page2_index = 1;
	}
	
	if(page2_index == 1)
	{
			OLED_ShowChar(100,2,'<',16);
			OLED_ShowChar(100,4,' ',16);
			OLED_ShowChar(100,6,' ',16);
			if(key_num ==3)
					set_data.light+=5;
			else if(key_num ==4)
					set_data.light-=5;
			if(set_data.light > 95)
				set_data.light = 95;
			if(set_data.light < 0)
				set_data.light = 0;
				/*写入内存数据*/
			STMFLASH_Write(FLASH_SAVE_ADDR,  &set_data.light,1);
	}
	if(page2_index == 2)
	{
			OLED_ShowChar(100,2,' ',16);
			OLED_ShowChar(100,4,'<',16);
			OLED_ShowChar(100,6,' ',16);
			if(mode == 1 || mode == 3)
			{
				if(key_num ==3)
					brightness_ccr+=2;
				else if(key_num ==4)
						brightness_ccr-=2;
				if(brightness_ccr > 100)
					brightness_ccr = 0;
				if(brightness_ccr < 0)
					brightness_ccr = 100;
			}			
	}
	if(page2_index == 3)
	{
			OLED_ShowChar(100,2,' ',16);
			OLED_ShowChar(100,4,' ',16);
			OLED_ShowChar(100,6,'<',16);
			if(mode == 1 || mode == 3)
			{
				if(key_num ==3)
					color_temp_ccr+=2;
				else if(key_num ==4)
						color_temp_ccr-=2;
				if(color_temp_ccr > 100)
					color_temp_ccr = 0;
				if(color_temp_ccr < 0)
					color_temp_ccr = 100;
			}			
	}
}

void page3(void)
{
	Time_Disp();
	
	OLED_ShowString(25, 0, "Set Time", 16);
	if(current_alarm == 0)
	{
			OLED_ShowString(0, 2, ">", 16);
			OLED_ShowString(0, 4, " ", 16);
	}
	else if(current_alarm == 1)
	{
			OLED_ShowString(0, 2, " ", 16);
			OLED_ShowString(0, 4, ">", 16);
	}

	OLED_ShowString(8, 2, "Start:", 16);
	OLED_ShowNum(80, 2, Alarm1.hour, 2, 16);
	OLED_ShowString(96, 2, ":", 16);
	OLED_ShowNum(104, 2, Alarm1.minute, 2, 16);

	OLED_ShowString(8, 4, "End:", 16);
	OLED_ShowNum(80, 4, Alarm2.hour, 2, 16);
	OLED_ShowString(96, 4, ":", 16);
	OLED_ShowNum(104, 4, Alarm2.minute, 2, 16);

	// 按键处理
	if(key_num) {  // 如果有按键按下
			if(current_alarm == 0) {  // 
					if(key_num == 3) {  // 按键3设置小时
									Alarm1.hour = (Alarm1.hour + 1) % 24;
					}
					else if(key_num == 4) {  // 按键4设置分钟
									Alarm1.minute = (Alarm1.minute + 1) % 60;
					}
					else if(key_num == 2) {  // 按键2切换到体温闹钟设置
									current_alarm = 1;
					}
			}
			else if(current_alarm == 1) {  //
					if(key_num == 3) {  // 按键3设置小时
									Alarm2.hour = (Alarm2.hour + 1) % 24;
					}
					else if(key_num == 4) {  // 按键4设置分钟
									Alarm2.minute = (Alarm2.minute + 1) % 60;
					}
					else if(key_num == 2) {  // 按键2切换回吃药闹钟设置
									current_alarm = 0;
					}
			}
	}
}
