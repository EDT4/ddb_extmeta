#include <stdlib.h>
#include "dynarray.h"

dynarray *dynarray_alloc(size_t elem_size,size_t initial_size){
	dynarray *out = malloc(sizeof(dynarray) + elem_size*initial_size);
	out->len = 0;
	out->size = initial_size;
	return out;
}

void* dynarray_index(dynarray *a,size_t elem_size,size_t index){
	return &a->elems[elem_size*index];
}

void* dynarray_postpend(dynarray **a,size_t elem_size){
	if((*a)->len >= (*a)->size){
		(*a)->size+= 10;
		*a = realloc(*a , sizeof(dynarray) + elem_size * (*a)->size);
	}
	void *out = dynarray_index(*a,elem_size,(*a)->len);
	(*a)->len+= 1;
	return out;
}

/*
void dynarray_push(dynarray* a,const void *elem,size_t elem_size){
	if(a->len >= a->size){
		a->size+= 10;
		a->elems = realloc(a->elems,elem_size*a->size);
	}
	memcpy(elems+(elem_size*a->len),elem,elem_size);
	a->len+= 1;
}
*/

string *string_alloc(size_t len){
	string *out = malloc(sizeof(string) + sizeof(char)*len);
	out->len = len;
	return out;
}
