/***************************************************************/
// 项目名称：
// 芯片类型:
// 功能:
// 研发人员：蓝才刚-20230926
// 开发时间:
/**************************************************************/

#include "Clients.h"

#include <string.h>
#include <stdio.h>

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：蓝才刚-20240611
***************************************************/
int clientIDCompare(void* a, void* b)
{
	Clients* client = (Clients*)a;
	/*printf("comparing clientdIDs %s with %s\n", client->clientID, (char*)b);*/
	return strcmp(client->clientID, (char*)b) == 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：蓝才刚-20240611
***************************************************/
int clientSocketCompare(void* a, void* b)
{
	Clients* client = (Clients*)a;
	/*printf("comparing %d with %d\n", (char*)a, (char*)b); */
	return client->net.socket == *(int*)b;
}
