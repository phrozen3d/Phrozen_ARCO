/***************************************************************/
// 项目名称：
// 芯片类型:
// 功能:
// 研发人员：蓝才刚-20230926
// 开发时间:
/**************************************************************/
#if !defined(_MUTEX_TYPE_H_)
#define _MUTEX_TYPE_H_

#if defined(WIN32) || defined(WIN64)
	#include <windows.h>
	#define mutex_type HANDLE
#else
	#include <pthread.h>
	#define mutex_type pthread_mutex_t*
#endif

#endif /* _MUTEX_TYPE_H_ */
