/*
 * import_maildir.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <locale.h>
#include <getopt.h>
#include <syslog.h>
#include <piler.h>


static int is_maildir_leaf(char *name){
   if(strcmp(name, "cur") == 0 || strcmp(name, "new") == 0) return 1;
   return 0;
}


/* ensure that a piler folder named 'name' exists under 'parent_id' and return
   its id. cur/ and new/ are maildir leaf directories: the folder name is the
   name of their parent directory, not "cur" or "new" themselves. */
static int ensure_folder(struct session_data *sdata, struct data *data, char *name, int parent_id){
   int folder = get_folder_id(sdata, name, parent_id);

   if(folder == ERR_FOLDER){
      folder = add_new_folder(sdata, data, name, parent_id);

      if(folder == ERR_FOLDER){
         printf("error: cannot get/add folder '%s' to parent id: %d\n", name, parent_id);
         return ERR_FOLDER;
      }
   }

   return folder;
}


int import_from_maildir(struct session_data *sdata, struct data *data, char *directory, struct counters *counters, struct config *cfg){
   DIR *dir;
   struct dirent *de;
   int rc=ERR, ret=OK, i=0;
   int folder;
   char *p, subdir[SMALLBUFSIZE];
   struct stat st;

   dir = opendir(directory);
   if(!dir){
      printf("cannot open directory: %s\n", directory);
      return ERR;
   }

   if(data->recursive_folder_names == 1 && data->folder == 0){
      char dirname[SMALLBUFSIZE];
      char *base;

      /* resolve the folder for this directory: its name is the last path
         component, or the parent component for maildir leaf directories
         (cur/new), attached to the root */
      p = strrchr(directory, '/');
      base = p ? p+1 : directory;
      if(*base == 0) base = directory;

      if(is_maildir_leaf(base)){
         snprintf(dirname, sizeof(dirname)-1, "%s", directory);
         p = strrchr(dirname, '/');
         if(p) *p = 0;
         p = strrchr(dirname, '/');
         base = p ? p+1 : dirname;
         if(*base == 0) base = dirname;
      }

      data->folder = ensure_folder(sdata, data, base, 0);

      if(data->folder == ERR_FOLDER){
         closedir(dir);
         return ERR;
      }
   }

   while((de = readdir(dir))){
      if(strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;

      snprintf(data->import->filename, SMALLBUFSIZE-1, "%s/%s", directory, de->d_name);

      if(stat(data->import->filename, &st) == 0){
         if(S_ISDIR(st.st_mode)){
            /* tmp/ holds messages still being delivered: importing it can
               archive a truncated message, and -r would unlink the half-written
               file. Skip it entirely. */
            if(data->recursive_folder_names == 1 && strcmp(de->d_name, "tmp") == 0) continue;

            folder = data->folder;

            /* cur/new belong to the current folder; any other subdirectory is
               a folder of its own, attached under the current one */
            if(data->recursive_folder_names == 1 && is_maildir_leaf(de->d_name) == 0){
               data->folder = ensure_folder(sdata, data, de->d_name, folder);

               if(data->folder == ERR_FOLDER){
                  closedir(dir);
                  return ERR;
               }
            }

            snprintf(subdir, sizeof(subdir)-1, "%s", data->import->filename);
            rc = import_from_maildir(sdata, data, subdir, counters, cfg);
            data->folder = folder;
            if(rc == ERR) ret = ERR;
         }
         else {

            if(S_ISREG(st.st_mode)){
               rc = import_message(sdata, data, counters, cfg);

               if(rc == OK) (data->import->tot_msgs)++;
               else if(rc == ERR){
                  printf("ERROR: error importing: '%s'\n", data->import->filename);
                  ret = ERR;
               }

               if(data->import->remove_after_import == 1 && rc != ERR) unlink(data->import->filename);

               i++;

               if(data->quiet == 0){ printf("processed: %7d\r", data->import->tot_msgs); fflush(stdout); }
            }
            else {
               printf("%s is not a file\n", data->import->filename);
            }

         }
      }
      else {
         printf("cannot stat() %s\n", data->import->filename);
      }

   }
   closedir(dir);

   if(data->import->table_id > 0){
      update_import_table(sdata, data);
   }

   return ret;
}
