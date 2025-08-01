#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sqlite3ext.h>
#include <time.h>
SQLITE_EXTENSION_INIT1

#define BLOB_SIZE sizeof(uint64_t)+sizeof(uint32_t)

inline static void buffer_write(uint8_t *buffer,uint64_t unix_time,uint32_t nano_sec){
	buffer[0]  = unix_time >> 56;
	buffer[1]  = unix_time >> 48;
	buffer[2]  = unix_time >> 40;
	buffer[3]  = unix_time >> 32;
	buffer[4]  = unix_time >> 24;
	buffer[5]  = unix_time >> 16;
	buffer[6]  = unix_time >>  8;
	buffer[7]  = unix_time >>  0;
	buffer[8]  = nano_sec  >> 24;
	buffer[9]  = nano_sec  >> 16;
	buffer[10] = nano_sec  >>  8;
	buffer[11] = nano_sec  >>  0;
}

inline static uint64_t buffer_read_unixtime(const uint8_t *buffer){
	return (uint64_t)buffer[7] <<  0
		| (uint64_t)buffer[6] <<  8
		| (uint64_t)buffer[5] << 16
		| (uint64_t)buffer[4] << 24
		| (uint64_t)buffer[3] << 32
		| (uint64_t)buffer[2] << 40
		| (uint64_t)buffer[1] << 48
		| (uint64_t)buffer[0] << 56;
}

inline static uint32_t buffer_read_nanoseconds(const uint8_t *buffer){
	return (uint32_t)buffer[11] <<  0
		| (uint32_t)buffer[10] <<  8
		| (uint32_t)buffer[9]  << 16
		| (uint32_t)buffer[8]  << 24;
}

static void timespec_from(sqlite3_context* context,int argc,sqlite3_value** argv){
	assert(argc == 2);

	if(sqlite3_value_type(argv[0]) != SQLITE_INTEGER || sqlite3_value_type(argv[1]) != SQLITE_INTEGER){
		sqlite3_result_error(context,"Type of arguments must be integer",-1);
		return;
	}

	uint8_t buffer[BLOB_SIZE];
	buffer_write(buffer,(uint64_t)sqlite3_value_int64(argv[0]),(uint32_t)sqlite3_value_int(argv[1]));

	sqlite3_result_blob(context,buffer,sizeof(buffer),SQLITE_TRANSIENT);
}

static void timespec_now(sqlite3_context* context,int argc,__attribute__ ((unused)) sqlite3_value** argv){
	assert(argc == 0);

	struct timespec ts;
	timespec_get(&ts,TIME_UTC);

	uint8_t buffer[BLOB_SIZE];
	buffer_write(buffer,(uint64_t)ts.tv_sec,(uint32_t)ts.tv_nsec);

	sqlite3_result_blob(context,buffer,sizeof(buffer),SQLITE_TRANSIENT);
}

#define TIMESPEC_INPUT_FN \
	assert(argc == 1);\
	if(sqlite3_value_type(argv[0]) != SQLITE_BLOB){\
		sqlite3_result_error(context,"Type of argument must be blob",-1);\
		return;\
	}\
	if(sqlite3_value_bytes(argv[0]) != BLOB_SIZE){\
		sqlite3_result_error(context,"Blob size of argument is incorrect",-1);\
		return;\
	}

static void timespec_unixtime(sqlite3_context* context,int argc,sqlite3_value** argv){
	TIMESPEC_INPUT_FN
	sqlite3_result_int64(context,buffer_read_unixtime(sqlite3_value_blob(argv[0])));
}

static void timespec_nano_seconds(sqlite3_context* context,int argc,sqlite3_value** argv){
	TIMESPEC_INPUT_FN
	sqlite3_result_int(context,buffer_read_nanoseconds(sqlite3_value_blob(argv[0])));
}

static void timespec_format(sqlite3_context* context,int argc,sqlite3_value** argv){
	TIMESPEC_INPUT_FN

	const uint8_t* input = sqlite3_value_blob(argv[0]);
	time_t   unixtime    = (time_t)buffer_read_unixtime(input);
	uint32_t nanoseconds = buffer_read_nanoseconds(input);

	char buffer[48]; //YYYY-MM-DD HH:MM:SS.xxxxxxxxx
	size_t len = strftime(buffer,sizeof(buffer),"%Y-%m-%d %H:%M:%S.",localtime(&unixtime));
	len+= snprintf(buffer+len,sizeof(buffer)-len,"%09d",nanoseconds);

    sqlite3_result_text(context,buffer,len,SQLITE_TRANSIENT);
}

int sqlite3_timespec_init(sqlite3* db,char** errmsg_ptr,const sqlite3_api_routines* api){
	(void)errmsg_ptr;
	SQLITE_EXTENSION_INIT2(api);

	sqlite3_create_function(db,"timespec_from"       ,2,SQLITE_UTF8 | SQLITE_INNOCUOUS | SQLITE_DETERMINISTIC,0,timespec_from        ,0,0);
	sqlite3_create_function(db,"timespec_now"        ,0,SQLITE_UTF8 | SQLITE_INNOCUOUS                       ,0,timespec_now         ,0,0);
	sqlite3_create_function(db,"timespec_unixtime"   ,1,SQLITE_UTF8 | SQLITE_INNOCUOUS | SQLITE_DETERMINISTIC,0,timespec_unixtime    ,0,0);
	sqlite3_create_function(db,"timespec_nanoseconds",1,SQLITE_UTF8 | SQLITE_INNOCUOUS | SQLITE_DETERMINISTIC,0,timespec_nano_seconds,0,0);
	sqlite3_create_function(db,"timespec_format"     ,1,SQLITE_UTF8 | SQLITE_INNOCUOUS                       ,0,timespec_format      ,0,0);

	return SQLITE_OK;
}
