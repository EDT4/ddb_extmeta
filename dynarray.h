#include <stdlib.h>

typedef struct{
	size_t len;
	size_t size;
	unsigned char elems[];
} dynarray;

dynarray *dynarray_alloc(size_t elem_size,size_t initial_size);
void* dynarray_index(dynarray *a,size_t elem_size,size_t index);
void* dynarray_postpend(dynarray **a,size_t elem_size);
//void dynarray_push(dynarray* a,const void* elem,size_t elem_size);

typedef struct{
	size_t len;
	char data[];
} string;

string *string_alloc(size_t len);
