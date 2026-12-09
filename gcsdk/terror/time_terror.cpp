#include "tier0/platform.h"
#include <time.h>
#include <stddef.h>
bool BGetLocalFormattedTime(time_t value,char *date,int dateSize,char *time,int timeSize)
{
 if(!date||!time||dateSize<=0||timeSize<=0)return false;
 date[0]=time[0]=0;
 struct tm local;
 if(localtime_s(&local,&value)!=0)return false;
 return strftime(date,static_cast<size_t>(dateSize),"%x",&local)>0 && strftime(time,static_cast<size_t>(timeSize),"%X",&local)>0;
}
