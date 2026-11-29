#include <fs.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdbool.h>


int  fat_init(FS *fs){

};
int  fat_load(FS *fs){

};
int  fat_flush(const FS *fs){

};
u16  fat_find_free(const FS *fs){

};
u32  fat_count_free(const FS *fs){

}
void fat_free_chain(FS *fs, u16 start_cluster){

};

