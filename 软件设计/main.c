#include "reg52.h"
#include "iic.h"
#include "ds1302.h"

//======================================================变量设置======================================================

//宏定义------------------------------------------------------------------

//	直行绿灯最长时间为30s、最短时间为10s
//	左转绿灯最长时间为30s、最短时间为10s
//	黄灯最长时间为5s、最短时间3s
//	红灯最长时间为65s、最短时间为23s
#define TIME_STRAIGHTGREENLED_MAX 30
#define TIME_STRAIGHTGREENLED_MIN 10
#define TIME_LEFTGREENLED_MAX 30
#define TIME_LEFTGREENLED_MIN 10
#define TIME_YELLOWLED_MAX 5
#define TIME_YELLOWLED_MIN 3

//	夜间时间的上下限
#define	NIGHT_START_MAX 0x24
#define	NIGHT_START_MIN 0x20
#define	NIGHT_END_MAX 0x04
#define	NIGHT_END_MIN 0x02

//夜间模式下行人过街时间
#define	TIME_NIGHTWALK 10

//端口自定义-------------------------------------------------------------------

//	矩阵键盘拓展口
sfr P4 = 0xC0;

//	矩阵键盘的设定
sbit C1 = P4^4;
sbit C2 = P4^2;
sbit C3 = P3^5;
sbit C4 = P3^4;

sbit R1 = P3^0;
sbit R2 = P3^1;
sbit R3 = P3^2;
sbit R4 = P3^3;

//	LED初始化设置
sbit L1 = P0^0;									// 南北方向 直行绿灯
sbit L2 = P0^1;									// 南北方向 左转绿灯
sbit L3 = P0^2;									// 南北方向 黄灯
sbit L4 = P0^3;									// 南北方向 红灯
sbit L5 = P0^4;									// 东西方向 直行绿灯
sbit L6 = P0^5;									// 东西方向 左转绿灯
sbit L7 = P0^6;									// 东西方向 黄灯
sbit L8 = P0^7;									// 东西方向 红灯


//DS1602时钟 初始化设置--------------------------------------------------------

unsigned char Write_DS1302_addr[7] = {0x80,0x82,0x84,0x86,0x88,0x8a,0x8c};
unsigned char Read_DS1302_addr[7] = {0x81,0x83,0x85,0x87,0x89,0x8b,0x8d};
unsigned char Timer[7] = {0x50,0x59,0x20,0x20,0x06,0x05,0x24};	// 秒，分，时，日，月，周，年

//E2PROM 初始化设置----------------------------------------------------------

//	E2PROM 地址
unsigned char e2p_Addr[9] = {0x10,0x20,0x21,0x22,0x23,0x24,0x025,0x26,0x27};


//全局变量 设置----------------------------------------------------------------

//模式控制变量******************************************************************

unsigned char Mode_LED = 1;							// 	红绿灯(LED)的显示模式：
													// 	1-NS直行绿灯EW红灯；2-NS左转绿灯EW红灯；3-NS黄灯EW红灯；
													// 	4-NS红灯EW直行绿灯；5-NS红灯EW左转绿灯；6-NS红灯EW黄灯

unsigned char Mode_SMG;								// 	数码管的显示界面控制
													// 	1-显示两个方向的剩余秒数；2-显示参数设置页面；3-DS1302时钟显示界面

unsigned char Mode_Set;								// 	参数设置模式：1-南北方向参数；2-东西方向参数；3-夜间开始时间、结束时间 设置
													//	注：数码管界面2有效

unsigned char Mode_SetLED;							//	数码管界面2时 显示的LED界面 控制
													//	1-直行绿灯时长；2-左转绿灯时长；3-黄灯

//开辟内存空间变量**************************************************************

unsigned char Time_LED[7] = {0,20,20,3,20,20,3};	// 	该路口 各LED显示模式（Mode_LED） 下的 显示时长
													//	注：0是为了变量统一设置的空值，无需考虑

unsigned char Time_LEDInit[7] = {0,20,20,3,20,20,3};//	各LED显示模式 下的 时长出厂配置，在一键出厂设置 时 用来装配使用

unsigned char Time_SetLED[7];						//	数码管界面2 下的 显示的相应LED的时长
													//	注：单独设置为了不影响数码管的正常使用

//定时器相关计时变量*******************************************************

unsigned char count_t;								// 	定时器计时中间单位
unsigned char time;									// 	红绿灯计时单位
unsigned char count_led;							//	LED在 直行绿灯切换左转绿灯、左转绿灯切换黄灯、红灯切换直行绿灯时 还剩3s时以一定频率闪烁提醒行人和机动车
													//	这个作为定时器记录频率的时间单位
bit Flag_LED;										//	LED显示状态的标志位：1-闪烁提醒状态，0-正常常量指示状态
bit	Flash_LED;										//	LED闪烁开关：1-正常显示，0-关灯

//夜间模式相关变量*******************************************************
bit Is_Daytime;										//	是否为夜间模式：1-白天；0-夜间
bit Flash_NightYellow;								//	夜间模式下的黄灯闪烁开关：1-正常显示,0-关灯
unsigned char Night_Start;							//	夜间开始时间
unsigned char Night_End;							//	夜间结束时间
unsigned char count_NightYellow;					//	定时器在夜间模式下的黄灯闪烁计时单位
unsigned char Mode_Night;							//	夜间模式下 行人过街模式：0-没人过街，1-南北方向过街，2-东西方向有人过街
bit	Flag_NightWalk;									//	夜间模式下 红绿灯 闪烁标志位：1：闪烁，0-不闪烁
unsigned char count_NightWalk;						//	定时器在夜间模式下 行人过街的计时单位
unsigned char count_NightLED;						//	夜间模式闪烁的计时单位
unsigned char time_NightWalk;						//	夜间模式下 的 行人过街计时单位（单位：s）
bit Flash_NightWalk;								//	夜间模式下 的 行人过街时倒计时闪烁开关：1-开，0-关

//紧急模式变量******************************************************************
bit Flag_EME;										//	紧急模式的标志位：1-进入紧急模式；0-正常模式
unsigned char count_eme;							//	紧急计时器 计时单位
bit Flash_EMERED;									//	紧急模式下 红灯闪烁开关
unsigned char copy_second;							//	紧急模式下 保存的ds1302 的秒数
bit Flag_Buzzer;									//	蜂鸣器鸣叫控制位

//一键出厂设置*******************************************************************
bit Flag_S19;										//	S19是否按下判断：1：按下；0-没按下
bit	Flag_Res;										//	是否恢复出厂设置：1-是；0-否
unsigned char count_res;							//	定时器 恢复出厂设置计时单位
unsigned char time_res;								//	定时器 恢复出厂设置计时时间

//数码管段码---------------------------------------------------------------------------
unsigned char code SMG_duanma[18] = {0xc0,0xf9,0xa4,0xb0,0x99,0x92,0x82,0xf8,0x80,0x90,0x88,0x80,0xc6,0xc0,0x86,0x8e,0xbf,0x7f};

	
//============================================================================================================================

	

//========================================================函数逻辑段==========================================================
	//函数预编译
//-----------------------系统--------------------------
	
	//系统初始化
void InitSystem();
	
	//寄存器片选
void SelectHC573(unsigned char channel);
	
//-----------------------工具--------------------------
	//通用延时
void Delay(unsigned int t);	

//-----------------------功能--------------------------
	//参数一键恢复出厂设置
void One_click_factory_reset();
	//参数保存、加载
void Save_e2p();
void Load_e2p();

	//系统时钟
void DS1302_Config();
void Read_DS1302_Time();

	//白天黑夜判断
void Judge_Daytime();

	//定时计数器
void InitTimer();
void ServiceTimer0();
void ServiceTimer1();

	//数码管
void ShowSMG_Bit(unsigned char pos, unsigned char value, unsigned int time);
void ShowSMG();

	//LED
void Mode_Show();
void ShowLED();

	//矩阵键盘
void ScanKeys_Arr();

	//紧急模式
void ShowLED_EME();
void Buzzer();
void ScanKeys_ArrEME();
void Emergency_Mode();

//----------------------------------------------------------
	
	
//-----------------通用延时函数-----------------
void Delay(unsigned int t)
{
	while(t--);
}

//-----------------模块寄存器片选函数-----------------
void SelectHC573(unsigned char channel)
{
	switch(channel)
	{
		case 4:
			P2 = (P2 & 0x1f) | 0x80;
		break;
		case 5:
			P2 = (P2 & 0x1f) | 0xa0;
		break;
		case 6:
			P2 = (P2 & 0x1f) | 0xc0;
		break;
		case 7:
			P2 = (P2 & 0x1f) | 0xe0;
		break;
	}
}
//-------------------------------------------------

//-------------------E2PROM模块---------------------
//	保存相应参数
void Save_e2p()
{
	unsigned char i;
	//	0x01-0x06：Time_LED[1~6];
	//	0x07~0x08：Night_Start,Night_End;
	
	//	保存参数
	for(i=1;i<7;i++)
	{
		I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[i]);
		I2CWaitAck();
		
		I2CSendByte(Time_SetLED[i]);
		I2CWaitAck();
		I2CStop();
		Delay(5000);
	}
	
	//	保存夜间时间
	I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[7]);
		I2CWaitAck();
		
		I2CSendByte(Night_Start);
		I2CWaitAck();
		I2CStop();
		Delay(5000);
	
	I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[8]);
		I2CWaitAck();
		
		I2CSendByte(Night_End);
		I2CWaitAck();
		I2CStop();
		Delay(5000);
}

//-----------------e2p的开机读取数据程序-----------------
void Load_e2p()
{
	unsigned char i;
	//	0x01-0x06：Time_LED[1~6];
	//	0x07~0x08：Night_Start,Night_End;
	
	//	读取参数
	for(i=1;i<7;i++)
	{
		I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[i]);
		I2CWaitAck();
		
		I2CStart();
		I2CSendByte(0xA1);//1010 0001
		I2CWaitAck();

		Time_SetLED[i]=I2CReceiveByte();
		I2CSendAck(1);
		I2CStop();
		Delay(5000);
	}
	
	//	加载夜间时间
	I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[7]);
		I2CWaitAck();
		
		I2CStart();
		I2CSendByte(0xA1);//1010 0001
		I2CWaitAck();

		Night_Start=I2CReceiveByte();
		I2CSendAck(1);
		I2CStop();
		Delay(5000);
	
	I2CStart();
		I2CSendByte(0xA0);//1010 0000
		I2CWaitAck();
		I2CSendByte(e2p_Addr[8]);
		I2CWaitAck();
		
		I2CStart();
		I2CSendByte(0xA1);//1010 0001
		I2CWaitAck();

		Night_End=I2CReceiveByte();
		I2CSendAck(1);
		I2CStop();
		Delay(5000);
}

//--------------------------------------------------

//--------------------DS1302时钟模块-------------------
// 输入计数初值
void DS1302_Config()
{
	unsigned char i;
	Write_Ds1302_Byte(0x8e,0x00);
	for(i=0;i<7;i++)
		Write_Ds1302_Byte(Write_DS1302_addr[i],Timer[i]);
	Write_Ds1302_Byte(0x8e,0x80);
}

// 读取DS1302时钟值
void Read_DS1302_Time()
{
	char i;
	for(i=0;i<7;i++)
		Timer[i] = Read_Ds1302_Byte(Read_DS1302_addr[i]);
}

//	判断此时是否为夜间，是否开启夜间模式：1-白天，0-黑夜
//	白天为4点~22点，夜间为22点~4点
void Judge_Daytime()
{
	//	白天模式
	if(Timer[2] < Night_Start && Timer[2] >= Night_End)
		Is_Daytime = 1;
	//	夜间模式
	else
		//	每次由夜间模式切换到白天模式初始化LED模式
		Is_Daytime = 0;
}
//-----------------------------------------------------


//-----------------计数器模块---------------------
void InitTimer()
{
	TH0 = (65536 - 50000) / 256;
	TL0 = (65536 - 50000) % 256;
	
	TH1 = (65536 - 50000) / 256;
	TL1 = (65536 - 50000) % 256;
	
	TMOD = 0x11;
	EA = 1;
	ET0 = 1;
	ET1 = 1;
	TR0 = 1;
	TR1 = 0;
}


void ServiceTimer0() interrupt 1
{
	unsigned char i;
	
	TH0 = (65536 - 50000) / 256;
	TL0 = (65536 - 50000) % 256;
	
	//	白天模式
	if(Is_Daytime)
	{
		count_t++;
		if(count_t == 20)
		{
			count_t = 0;
			time--;
			
			if(time == 0)
			{
				Mode_LED++;
				if(Mode_LED == 7)
					Mode_LED = 1;
				
				for(i=0;i<7;i++)
					Time_LED[i] = Time_SetLED[i];
				
				time = Time_LED[Mode_LED];
			}
		}
		
		//	白天红绿灯最后3s闪烁判断逻辑段
			if(Flag_LED)
			{
				count_led++;
				if(count_led == 10)
				{
					count_led = 0;
					Flash_LED =~ Flash_LED;
				}
			 }
	}
	
	//	夜间模式
	if(Is_Daytime == 0)
	{
		//	没有行人要过街
		if(Mode_Night == 0)
		{
			count_NightYellow++;
			if(count_NightYellow == 5)
			{
				count_NightYellow = 0;
				Flash_NightYellow =~ Flash_NightYellow;
			}
		}
		//	有人要过街
		else if(Mode_Night == 1 || Mode_Night == 2)
		{
			count_NightWalk++;
			if(count_NightWalk == 20)
			{
				count_NightWalk = 0;
				time_NightWalk--;
				
				if(time_NightWalk == 0)
				{
					time_NightWalk = TIME_NIGHTWALK;
					Mode_Night = 0;
				}
			}
			
			//	夜间模式是否闪烁判断
			if(Flag_NightWalk)
			{
				count_NightLED++;
				if(count_NightLED == 10)
				{
					count_NightLED = 0;
					Flash_NightWalk =~ Flash_NightWalk;
				}
			}
		}
	}
	
	//	一键恢复出厂设置，按下3秒有效
	if(Flag_S19)
	{
		count_res++;
		if(count_res == 20)
		{
			count_res = 0;
			
			//	按到3s
			time_res++;
			if(time_res >= 3)
			{
				time_res = 0;
				Flag_Res = 1;
			}
		}
	}
}


//-----------------紧急模式专用计时器-----------------
void ServiceTimer1() interrupt 3
{
	TH1 = (65536 - 50000) / 256;
	TL1 = (65536 - 50000) % 256;
	
	count_eme++;
	if(count_eme == 5)
	{
		count_eme = 0;
		
		//	红灯闪烁,蜂鸣器鸣叫
		Flash_EMERED =~ Flash_EMERED;
		Flag_Buzzer =~ Flag_Buzzer;
	}
}

//-------------------------------------------------


//-------------------数码管显示模块------------------
void ShowSMG_Bit(unsigned char pos, unsigned char value, unsigned int time)
{
	SelectHC573(6);
	P0 = 0x01 << pos;
	SelectHC573(7);
	P0 = value;
	Delay(time);
	P0 = 0xff;
}


void ShowSMG()
{
	//	红灯的剩余时间
	unsigned char time_RedLED = 0;
	
	// 模式一：显示南北、东西方向上的剩余时间
	if(Mode_SMG == 1)
	{
		//	白天模式下
		if(Is_Daytime)
		{
			//	高四位 为 南北方向 的 剩余时间（单位：s）
			//	低四位 为 东西方向 的 剩余时间（单位：s）
			//	显示格式为 方向,-,Time_LED
			
			//	根据红绿灯模式显示不同的界面

				//	模式一：南北 直行绿灯；东西 红灯
			if(Mode_LED == 1)
			{
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(1,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(2,SMG_duanma[time%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
				
				//	换算东西方向上的红灯剩余时间
				time_RedLED = Time_LED[2] + Time_LED[3] + time;
				
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(5,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(6,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
				
				//	模式二：南北 左转绿灯；东西 红灯
			else if(Mode_LED == 2)
			{
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(1,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(2,SMG_duanma[time%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
				
				//	换算东西方向上的红灯剩余时间
				time_RedLED = Time_LED[3] + time;
				
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(5,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(6,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
				
				//	模式三：南北 黄灯；东西 红灯
			else if(Mode_LED == 3)
			{
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(1,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(2,SMG_duanma[time%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
				
				//	换算东西方向上的红灯剩余时间
				time_RedLED = time;
					
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(5,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(6,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
				
				//	模式四：南北 红灯；东西 直行绿灯
			else if(Mode_LED == 4)
			{
				//	换算东西方向上的红灯剩余时间
				time_RedLED = Time_LED[5] + Time_LED[6] + time;
				
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(1,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(2,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
					
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(5,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(6,SMG_duanma[time%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
				
				//	模式五：南北 红灯；东西 左转绿灯
			else if(Mode_LED == 5)
			{
				//	换算东西方向上的红灯剩余时间
				time_RedLED = Time_LED[6] + time;
				
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(1,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(2,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
					
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(5,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(6,SMG_duanma[time%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
				
				//	模式六：南北 红灯；东西 黄灯
			else if(Mode_LED == 6)
			{
				//	换算东西方向上的红灯剩余时间
				time_RedLED = time;
					
				//	南北方向
				ShowSMG_Bit(0,0xbf,1000);
				if(time_RedLED > 9)
					ShowSMG_Bit(1,SMG_duanma[time_RedLED/10],1000);
				if(time_RedLED >= 0)
					ShowSMG_Bit(2,SMG_duanma[time_RedLED%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
					
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time > 9)
					ShowSMG_Bit(5,SMG_duanma[time/10],1000);
				if(time >= 0)
					ShowSMG_Bit(6,SMG_duanma[time%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
		}
		//	夜间模式下
		if(Is_Daytime == 0)
		{
			//	夜间没有行人模式
			if(Mode_Night == 0)
			{
				ShowSMG_Bit(0,0xff,1000);
				ShowSMG_Bit(1,0xff,1000);
				ShowSMG_Bit(2,0xff,1000);
				ShowSMG_Bit(3,0xff,1000);
				ShowSMG_Bit(4,0xff,1000);
				ShowSMG_Bit(5,0xff,1000);
				ShowSMG_Bit(6,0xff,1000);
				ShowSMG_Bit(7,0xff,1000);
			}
			//	夜间模式有行人
			else if(Mode_Night == 1 || Mode_Night == 2)
			{
				ShowSMG_Bit(0,0xbf,1000);
				if(time_NightWalk > 9)
					ShowSMG_Bit(1,SMG_duanma[time_NightWalk/10],1000);
				if(time_NightWalk >= 0)
					ShowSMG_Bit(2,SMG_duanma[time_NightWalk%10],1000);
				ShowSMG_Bit(3,0xbf,1000);
					
				//	东西方向
				ShowSMG_Bit(4,0xbf,1000);
				if(time_NightWalk > 9)
					ShowSMG_Bit(5,SMG_duanma[time_NightWalk/10],1000);
				if(time_NightWalk >= 0)
					ShowSMG_Bit(6,SMG_duanma[time_NightWalk%10],1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
		}
	}
	
	//	模式二：参数设置界面
	else if(Mode_SMG == 2)
	{
		//	南北方向 的 参数设置界面
		if(Mode_Set == 1)
		{
			ShowSMG_Bit(0,SMG_duanma[12],1000);
			ShowSMG_Bit(1,0xbf,1000);
			ShowSMG_Bit(2,SMG_duanma[1],1000);
			
			if(Mode_SetLED == 1)
			{
				ShowSMG_Bit(3,0xbf,1000);
			}
			else if(Mode_SetLED == 2)
			{
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
			}
			else if(Mode_SetLED == 3)
			{
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
				ShowSMG_Bit(5,0xbf,1000);
			}
			
			if(Time_SetLED[Mode_SetLED] > 9)
				ShowSMG_Bit(6,SMG_duanma[Time_SetLED[Mode_SetLED]/10],1000);
			if(Time_SetLED[Mode_SetLED] >= 0)
				ShowSMG_Bit(7,SMG_duanma[Time_SetLED[Mode_SetLED]%10],1000);
		}
		//	东西方向 的 参数设置界面
		else if(Mode_Set == 2)
		{
			ShowSMG_Bit(0,SMG_duanma[12],1000);
			ShowSMG_Bit(1,0xbf,1000);
			ShowSMG_Bit(2,SMG_duanma[2],1000);
			
			if(Mode_SetLED == 4)
			{
				ShowSMG_Bit(3,0xbf,1000);
			}
			else if(Mode_SetLED == 5)
			{
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
			}
			else if(Mode_SetLED == 6)
			{
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
				ShowSMG_Bit(5,0xbf,1000);
			}
			
			if(Time_SetLED[Mode_SetLED] > 9)
				ShowSMG_Bit(6,SMG_duanma[Time_SetLED[Mode_SetLED]/10],1000);
			if(Time_SetLED[Mode_SetLED] >= 0)
				ShowSMG_Bit(7,SMG_duanma[Time_SetLED[Mode_SetLED]%10],1000);
		}
		//	夜间 开始、结束 时间的设定
		else if(Mode_Set == 3)
		{
			ShowSMG_Bit(0,SMG_duanma[12],1000);
			ShowSMG_Bit(1,0xbf,1000);
			ShowSMG_Bit(2,0xbf,1000);
			if(Night_Start > 9)
				ShowSMG_Bit(3,SMG_duanma[Night_Start/16],1000);
			if(Night_Start >= 0)
				ShowSMG_Bit(4,SMG_duanma[Night_Start%16],1000);
			ShowSMG_Bit(5,0xbf,1000);
			if(Night_End >= 0)
				ShowSMG_Bit(6,SMG_duanma[Night_End/16],1000);
			if(Time_SetLED[Mode_SetLED] >= 0)
				ShowSMG_Bit(7,SMG_duanma[Night_End%16],1000);
		}
	}
	
	// 模式三：时间界面 ———— DS1302时钟显示
	if(Mode_SMG == 3)
	{
		ShowSMG_Bit(0,SMG_duanma[Timer[2]/16],1000);
		ShowSMG_Bit(1,SMG_duanma[Timer[2]%16],1000);
		ShowSMG_Bit(2,0xbf,1000);
		ShowSMG_Bit(3,SMG_duanma[Timer[1]/16],1000);
		ShowSMG_Bit(4,SMG_duanma[Timer[1]%16],1000);
		ShowSMG_Bit(5,0xbf,1000);
		ShowSMG_Bit(6,SMG_duanma[Timer[0]/16],1000);
		ShowSMG_Bit(7,SMG_duanma[Timer[0]%16],1000);
	}
}



// --------------------白天、黑夜是否闪烁控制函数------------------------

void Mode_Show()
{
	//	白天模式
	if(Is_Daytime)
	{
		if(Mode_LED == 1 || Mode_LED == 2 || Mode_LED == 4 || Mode_LED == 5)
		{
			if(time <= 3 && time >= 0)
				//	闪烁标志位打开
				Flag_LED = 1;
			else 
				//	闪烁标志位关闭，LED为正常模式
				Flag_LED = 0;
		}
	}
	
	//	夜间模式
	if(Is_Daytime == 0)
	{
		//	预警时间
		if(time_NightWalk <= 3 && time_NightWalk >=0)
			Flag_NightWalk = 1;
		else
			Flag_NightWalk = 0;
	}
}


void ShowLED()
{
	SelectHC573(4);	
	
	//	白天模式
	if(Is_Daytime)
	{
		//	判断闪烁
		if(Flash_LED)
		{
			//	模式一：南北 直行绿灯；东西 红灯
			if(Mode_LED == 1)
			{
				P0 = 0xff;
				L1 = 0;
				L8 = 0;
			}
				
			//	模式二：南北 左转绿灯；东西 红灯
			else if(Mode_LED == 2)
			{
				P0 = 0xff;
				L2 = 0;
				L8 = 0;
			}
				
			//	模式三：南北 黄灯；东西 红灯
			else if(Mode_LED == 3)
			{
				P0 = 0xff;
				L3 = 0;
				L8 = 0;
			}
				
			//	模式四：南北 红灯；东西 直行绿灯
			else if(Mode_LED == 4)
			{
				P0 = 0xff;
				L4 = 0;
				L5 = 0;
			}
				
			//	模式五：南北 红灯；东西 左转绿灯
			else if(Mode_LED == 5)
			{
				P0 = 0xff;
				L4 = 0;
				L6 = 0;
			}
			
			//	模式六：南北 红灯；东西 黄灯
			else if(Mode_LED == 6)
			{
				P0 = 0xff;
				L4 = 0;
				L7 = 0;
			}
		}
		
		else
		{
			//	模式一：南北 直行绿灯 关灯；东西 红灯
			if(Mode_LED == 1)
			{
				P0 = 0xff;
				L8 = 0;
			}
				
			//	模式二：南北 左转绿灯 关灯；东西 红灯
			else if(Mode_LED == 2)
			{
				P0 = 0xff;
				L8 = 0;
			}
			
			//	模式三：南北 黄灯 开灯；东西 红灯
			else if(Mode_LED == 3)
			{
				P0 = 0xff;
				L3 = 0;
				L8 = 0;
			}
				
			//	模式四：南北 红灯；东西 直行绿灯 关灯
			else if(Mode_LED == 4)
			{
				P0 = 0xff;
				L4 = 0;
			}
				
			//	模式五：南北 红灯；东西 左转绿灯 关灯
			else if(Mode_LED == 5)
			{
				P0 = 0xff;
				L4 = 0;
			}
			
			//	模式六：南北 红灯；东西 黄灯 开灯
			else if(Mode_LED == 6)
			{
				P0 = 0xff;
				L4 = 0;
				L7 = 0;
			}
		}
	}
	
	//	夜间模式,有行人就给一定时间的其方向的绿灯，没人就黄灯闪烁
	if(Is_Daytime == 0)
	{
		//	夜间模式为无行人
		if(Mode_Night == 0)
		{
			if(Flash_NightYellow)
			{
				P0 = 0xff;
				L3 = 0;
				L7 = 0;
			}
			else
				P0 = 0xff;
		}
		
		//	南北方向有行人
		else if(Mode_Night == 1)
		{
			if(Flash_NightWalk)
			{
				P0 = 0xff;
				L1 = 0;
				L8 = 0;
			}
			else
				P0 = 0xff;
		}
		//	东西方向有行人
		else if(Mode_Night == 2)
		{
			if(Flash_NightWalk)
			{
				P0 = 0xff;
				L4 = 0;
				L5 = 0;
			}
			else
				P0 = 0xff;
		}
	}
}
// -------------------------------------------------------

//------------------------矩阵键盘------------------------
void ScanKeys_Arr()
{
	unsigned char i;
	// S19
	//	一键恢复出厂设置
	R1 = 0;
	R2 = R3 = R4 = 1;
	if(C4 == 0)
	{
		Delay(100);
		if(C4 == 0)
		{
			while(C4 == 0)
			{
				Flag_S19 = 1;
				if(Flag_Res)
				{
					One_click_factory_reset();
				}
				Read_DS1302_Time();
				Judge_Daytime();
				Mode_Show();
				ShowLED();
				ShowSMG();
			}
			Flag_S19 = 0;
			count_res = 0;
			time_res = 0;
		}
		while(C4 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S7
	//	紧急模式判断
	R1 = 0;
	R2 = R3 = R4 = 1;
	if(C1 == 0)
	{
		Delay(100);
		if(C1 == 0)
			Flag_EME = 1;
		while(C1 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S13
	//	设定值保存
	R3 = 0;
	R1 = R2 = R4 = 1;
	if(C3 == 0)
	{
		Delay(100);
		if(C3 == 0)
		{
			Save_e2p();
			
			for(i=0;i<100;i++)
			{
				ShowSMG_Bit(0,0xbf,1000);
				ShowSMG_Bit(1,0xbf,1000);
				ShowSMG_Bit(2,0xbf,1000);
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
				ShowSMG_Bit(5,0xbf,1000);
				ShowSMG_Bit(6,0xbf,1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
		}
		while(C3 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S17
	//	设定值加载
	R3 = 0;
	R1 = R2 = R4 = 1;
	if(C4 == 0)
	{
		Delay(100);
		if(C4 == 0)
		{
			Load_e2p();
			for(i=0;i<100;i++)
			{
				ShowSMG_Bit(0,0xbf,1000);
				ShowSMG_Bit(1,0xbf,1000);
				ShowSMG_Bit(2,0xbf,1000);
				ShowSMG_Bit(3,0xbf,1000);
				ShowSMG_Bit(4,0xbf,1000);
				ShowSMG_Bit(5,0xbf,1000);
				ShowSMG_Bit(6,0xbf,1000);
				ShowSMG_Bit(7,0xbf,1000);
			}
		}
		while(C4 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S4
	//	数码管界面模式切换
	R4 = 0;
	R1 = R2 = R3 = 1;
	if(C1 == 0)
	{
		Delay(100);
		if(C1 == 0)
		{
			Mode_SMG++;
			if(Mode_SMG == 4)
			{
				Mode_SMG = 1;
				Mode_SetLED = 1;
				Mode_Set = 1;
			}
		}
		while(C1 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S5
	//	数码管参数设置界面时响应，控制设置的界面
	R3 = 0;
	R1 = R2 = R4 = 1;
	if(C1 == 0)
	{
		Delay(100);
		if(C1 == 0)
		{
			if(Mode_SMG == 2)
			{
				Mode_Set++;
				//	如果 之后为 南北方向 则LED显示模式从1开始，反之则从4开始
				if(Mode_Set == 2)
					Mode_SetLED = 4;
				
				if(Mode_Set == 4)
				{
					Mode_Set = 1;
					Mode_SetLED = 1;
				}
			}
		}
		while(C1 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S6
	//	数码管参数设置界面时响应，控制设置哪个参数
	//	依次为 直行绿灯时长 -> 左转绿灯时长 -> 黄灯时长
	R2 = 0;
	R1 = R3 = R4 = 1;
	if(C1 == 0)
	{
		Delay(100);
		if(C1 == 0)
		{
			if(Mode_SMG == 2)
			{
				Mode_SetLED++;
				//	如果 之后为 南北方向 则LED显示模式在123之中循环，东西方向 则在456之中循环
				if(Mode_Set == 1)
				{
					if(Mode_SetLED >= 4)
						Mode_SetLED = 1;
				}
				if(Mode_Set == 2)
				{
					if(Mode_SetLED >= 7)
						Mode_SetLED = 4;
				}
			}
		}
		while(C1 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S11
	//	数码管参数设置界面时响应，使此时显示的参数的值+1
	R1 = 0;
	R2 = R3 = R4 = 1;
	if(C2 == 0)
	{
		Delay(100);
		if(C2 == 0)
		{
			//	在模式二下相应
			if(Mode_SMG == 2)
			{
				if(Mode_Set == 3)
				{
					if(Night_Start < NIGHT_START_MAX)
						Night_Start++;
				}
			}
		}
		while(C2 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S10
	//	数码管参数设置界面时响应，使此时显示的参数的值+1
	R2 = 0;
	R1 = R3 = R4 = 1;
	if(C2 == 0)
	{
		Delay(100);
		if(C2 == 0)
		{
			//	在模式二下相应
			if(Mode_SMG == 2)
			{
				if(Mode_Set == 3)
				{
					if(Night_Start > NIGHT_START_MIN)
						Night_Start--;
				}
			}
		}
		while(C2 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	
	// S9
	//	数码管参数设置界面时响应，使此时显示的参数的值+1
	R3 = 0;
	R1 = R2 = R4 = 1;
	if(C2 == 0)
	{
		Delay(100);
		if(C2 == 0)
		{
			//	在模式二下相应
			if(Mode_SMG == 2)
			{
				if(Mode_Set != 3)
				{
					//	处于南北方向和东西方向的直行绿灯界面时，可以在不超过阈值的条件下+1
					if(Mode_SetLED == 1 || Mode_SetLED == 4)
					{
						if(Time_SetLED[Mode_SetLED] <  TIME_STRAIGHTGREENLED_MAX)
							Time_SetLED[Mode_SetLED]++;
					}
					//	处于南北方向和东西方向的左转绿灯界面时，可以在不超过阈值的条件下+1
					else if(Mode_SetLED == 2 || Mode_SetLED == 5)
					{
						if(Time_SetLED[Mode_SetLED] <  TIME_LEFTGREENLED_MAX)
							Time_SetLED[Mode_SetLED]++;
					}
					//	处于南北方向和东西方向的黄灯界面时，可以在不超过阈值的条件下+1
					else if(Mode_SetLED == 3 || Mode_SetLED == 6)
					{
						if(Time_SetLED[Mode_SetLED] <  TIME_YELLOWLED_MAX)
							Time_SetLED[Mode_SetLED]++;
					}
				}
				else
				{
					if(Night_End < NIGHT_END_MAX)
						Night_End++;
				}
			}
		}
		while(C2 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S8
	//	数码管参数设置界面时响应，使此时显示的参数的值-1
	R4 = 0;
	R1 = R2 = R3 = 1;
	if(C2 == 0)
	{
		Delay(100);
		if(C2 == 0)
		{
			//	在模式二下相应
			if(Mode_SMG == 2)
			{
				if(Mode_Set != 3)
				{
					//	处于南北方向和东西方向的直行绿灯界面时，可以在不低于阈值的条件下-1
					if(Mode_SetLED == 1 || Mode_SetLED == 4)
					{
						if(Time_SetLED[Mode_SetLED] >  TIME_STRAIGHTGREENLED_MIN)
							Time_SetLED[Mode_SetLED]--;
					}
					//	处于南北方向和东西方向的左转绿灯界面时，可以在不低于阈值的条件下-1
					else if(Mode_SetLED == 2 || Mode_SetLED == 5)
					{
						if(Time_SetLED[Mode_SetLED] >  TIME_LEFTGREENLED_MIN)
							Time_SetLED[Mode_SetLED]--;
					}
					//	处于南北方向和东西方向的黄灯界面时，可以在不低于阈值的条件下-1
					else if(Mode_SetLED == 3 || Mode_SetLED == 6)
					{
						if(Time_SetLED[Mode_SetLED] >  TIME_YELLOWLED_MIN)
							Time_SetLED[Mode_SetLED]--;
					}
				}
				//	夜间结束时间 -1
				else
				{
					if(Night_End > NIGHT_END_MIN)
						Night_End--;
				}
			}
		}
		while(C2 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S12
	//	夜间模式下，南北方向行人过街按钮
	R4 = 0;
	R1 = R2 = R3 = 1;
	if(C3 == 0)
	{
		Delay(100);
		if(C3 == 0)
		{
			if(Is_Daytime == 0 && Mode_Night == 0)
				Mode_Night = 1;
		}
		while(C3 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
	
	// S16
	//	夜间模式下，东西方向行人过街按钮
	R4 = 0;
	R1 = R2 = R3 = 1;
	if(C4 == 0)
	{
		Delay(100);
		if(C4 == 0)
		{
			if(Is_Daytime == 0 && Mode_Night == 0)
				Mode_Night = 2;
		}
		while(C4 == 0)
		{
			ShowLED();
			ShowSMG();
		}
	}
}


//---------------------------紧急模式---------------------------

//	紧急模式下的数码管显示函数
void ShowLED_EME()
{
	SelectHC573(4);
	
	//	红灯开
	if(Flash_EMERED)
	{
		P0 = 0xff;
		L4 = 0;
		L8 = 0;
	}
	//	红灯关
	else
		P0 = 0xff;
}

//	蜂鸣器鸣叫
void Buzzer()
{
	SelectHC573(5);
	
	if(Flag_Buzzer)	
		P0 = 0x40;
	else
		P0 = 0x00;
}

//	判断跳出紧急模式
void ScanKeys_ArrEME()
{
	// S19
	//	紧急模式判断
	R1 = 0;
	R2 = R3 = R4 = 1;
	if(C1 == 0)
	{
		Delay(100);
		if(C1 == 0)
		{
			Flag_EME = 0;
			TR1 = 0;
			TR0 = 1;
			
			SelectHC573(5);
			P0 = 0x00;
		}
		while(C1 == 0)
		{
			ShowLED_EME();
			ShowSMG();
		}
	}
}

//	紧急模式处理函数
void Emergency_Mode()
{
	if(Flag_EME)
	{
		//	暂停相关功能，开启紧急模式专用计时器
		TR0 = 0;
		TR1 = 1;
		Mode_SMG = 1;
		
		while(Flag_EME)
		{	
			//	显示模块
			ShowLED_EME();
			ShowSMG();
			
			//	蜂鸣器模块
			Buzzer();
			
			//	判断跳出紧急模式
			ScanKeys_ArrEME();
		}
	}
}
//------------------------------------------------------------

//-----------------------一键恢复出厂设置-----------------------------

void One_click_factory_reset()
{
	unsigned char i;
	
	for(i=1;i<7;i++)
		Time_SetLED[i] = Time_LEDInit[i];
	Night_Start = 34;
	Night_End = 4;
					
	Save_e2p();
	Load_e2p();
	for(i=1;i<7;i++)
		Time_LED[i] = Time_SetLED[i];
	Mode_LED = 1;
	Mode_Night = 0;
	Mode_Set = 1;
	Mode_SetLED = 1;
		
	for(i=0;i<100;i++)
	{
		ShowSMG_Bit(0,0xbf,1000);
		ShowSMG_Bit(1,0xbf,1000);
		ShowSMG_Bit(2,0xbf,1000);
		ShowSMG_Bit(3,0xbf,1000);
		ShowSMG_Bit(4,0xbf,1000);
		ShowSMG_Bit(5,0xbf,1000);
		ShowSMG_Bit(6,0xbf,1000);
		ShowSMG_Bit(7,0xbf,1000);
	}	
	Flag_Res = 0;
}

//------------------------------------------------------------


//------------------------系统 初始化设置-------------------------------
void InitSystem()
{
	unsigned char i;
	
	SelectHC573(5);
	P0 = 0x00;
	
	//	关闭所有LED
	SelectHC573(4);
	P0 = 0xff;
	
	//	白天从直行绿灯开始计时
	time = Time_LED[1];
	//	数码管显示从显示剩余时间界面开始
	Mode_SMG = 1;
	//	设置界面从南北方向的时长设置开始
	Mode_Set = 1;
	//	设置界面从直行绿灯参数开始设置
	Mode_SetLED = 1;
	//	闪烁标志位，默认为关
	Flag_LED = 0;
	//	闪烁开关，默认为LED灯亮
	Flash_LED = 1;
	//	夜间的模式初始化,默认为没有行人
	Mode_Night = 0;
	//	夜间的行人过街时长初始化
	time_NightWalk = TIME_NIGHTWALK;
	//	夜间黄灯闪烁的开关默认为开
	Flash_NightYellow = 1;
	//	夜间行走灯的开关默认为开
	Flash_NightWalk = 1;
	//	紧急模式默认为关
	Flag_EME = 0;
	
	//	夜间上下限初始化
	Night_Start = 34;
	Night_End = 4;
	
	//	初始化显示时长
	for(i=1;i<7;i++)
		Time_SetLED[i] = Time_LED[i];
}
	
void main()
{
	InitSystem();
	InitTimer();
	DS1302_Config();
	while(1)
	{
		Read_DS1302_Time();
		Judge_Daytime();
		ScanKeys_Arr();
		Mode_Show();
		ShowLED();
		ShowSMG();
		Emergency_Mode();
	}
}