#include <fs.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdbool.h>

/* --- dir.c (Pedro Michalski) --- */
int  to_8_3(const char *input, char out[11]){

};
int  dir_init(FS *fs){

};
int  dir_load(FS *fs){

};
int  dir_flush(const FS *fs){

};
int  dir_find_entry(const FS *fs, const char name_8_3[11]){

};
int  dir_find_free(const FS *fs){

};
int  fs_copy_in(FS *fs, const char *src_path, const char *dest_name){
    
};
int  fs_copy_out(FS *fs, const char *src_name, const char *dest_path){

};
void fs_list(const FS *fs){

};
int  fs_remove(FS *fs, const char *name){

};
