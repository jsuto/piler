/*
 * import_imap.c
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
#include <curl/curl.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <locale.h>
#include <getopt.h>
#include <syslog.h>
#include <piler.h>

#define SSL_SETUP(curl, data)  \
   if(!strncmp(data->import->server, "imaps://", 8)) {    \
      curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);  \
      if(data->import->verifyssl == 0) {                \
         curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);    \
         curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);    \
      }                                   \
   }

void free_folder_list(struct FolderList *list){
   if(list){
      for(size_t i=0; i<list->count; i++){
         free(list->folders[i]);
      }

      if(list->folders && list->count){
         free(list->folders);
      }

      list->folders = NULL;
      list->count = 0;
   }
}

static size_t callback(void *contents, size_t size, size_t nmemb, void *userp){
   size_t realsize = size * nmemb;
   struct MemoryStruct *mem = (struct MemoryStruct *)userp;

   if(mem->size < mem->written_size + realsize + 1){
      int howmuch = realsize < BIGBUFSIZE ? BIGBUFSIZE : realsize;
      mem->memory = realloc(mem->memory, mem->size + howmuch + 1);
      if(mem->memory == NULL) {
         fprintf(stderr, "realloc() error: %s:%d\n", __func__, __LINE__);
         return 0;
      }
      mem->size += howmuch;
   }

   memcpy(&(mem->memory[mem->written_size]), contents, realsize);
   mem->written_size += realsize;
   mem->memory[mem->written_size] = 0;

   return realsize;
}


struct FolderList* list_folders_curl(CURL *curl, struct data *data){
   CURLcode res;
   struct MemoryStruct chunk;

   struct FolderList *result = malloc(sizeof(struct FolderList));
   if(!result){
      fprintf(stderr, "malloc() error: %s:%d\n", __func__, __LINE__);
      return NULL;
   }

   result->count = 0;

   chunk.memory = malloc(1);
   chunk.written_size = 0;
   chunk.size = 0;

   curl_easy_reset(curl);
   curl_easy_setopt(curl, CURLOPT_URL, data->import->server);
   curl_easy_setopt(curl, CURLOPT_USERNAME, data->import->username);
   curl_easy_setopt(curl, CURLOPT_PASSWORD, data->import->password);
   curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, callback);
   curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

   SSL_SETUP(curl, data);

   res = curl_easy_perform(curl);
   if(res != CURLE_OK){
      fprintf(stderr, "Curl perform failed: %s\n", curl_easy_strerror(res));
      goto cleanup3;
   }

   int rc;
   char buf[MAXBUFSIZE];
   char *p = chunk.memory;

   if(data->import->folder_imap){
      char tmpbuf[SMALLBUFSIZE];

      snprintf(tmpbuf, sizeof(tmpbuf)-1, "* LIST (\\HasNoChildren) \".\" \"%s\"\r\n", data->import->folder_imap);
      p = tmpbuf;
   }

   do {
      memset(buf, 0, sizeof(buf));
      p = split(p, '\n', buf, sizeof(buf)-1, &rc);

      if(*buf == '\0') continue;

      int len = strlen(buf);
      if(len < 5) continue;

      // Folder listings look like below
      // * LIST (\HasNoChildren) "." "fol der"
      // * LIST (\HasNoChildren) "." INBOX

      char *q = strchr(buf, '"');
      if(!q) continue;
      q = strchr(q+1, '"');
      if(!q) continue;

      if(result->count == 0){
         result->folders = malloc(sizeof(char*));
      } else {
         result->folders = realloc(result->folders, (result->count + 1) * sizeof(char*));
      }

      if(!result->folders){
         free(result);
         fprintf(stderr, "malloc() error: %s:%d\n", __func__, __LINE__);
         return NULL;
      }

      size_t name_len = strlen(q+2);
      char *folder_name = malloc(name_len + 3); // +3 for potential quotes and null terminator
      if(!folder_name){
         free_folder_list(result);
         fprintf(stderr, "malloc() error: %s:%d\n", __func__, __LINE__);
         return NULL;
      }

      snprintf(folder_name, name_len, "%s", q+2);
      result->folders[result->count++] = folder_name;
   } while(p);

cleanup3:
   free(chunk.memory);
   return result;
}


int examine_imap_folder(CURL *curl, struct data *data, const char *folder){
    CURLcode res;
    struct MemoryStruct chunk;
    long n_messages = 0;

    chunk.memory = malloc(1);
    chunk.written_size = 0;
    chunk.size = 0;

    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, data->import->server);
    curl_easy_setopt(curl, CURLOPT_USERNAME, data->import->username);
    curl_easy_setopt(curl, CURLOPT_PASSWORD, data->import->password);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

    SSL_SETUP(curl, data);

    char command[SMALLBUFSIZE];
    snprintf(command, sizeof(command), "EXAMINE %s", folder);
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, command);

    res = curl_easy_perform(curl);
    if(res != CURLE_OK){
       fprintf(stderr, "Curl perform failed: %s\n", curl_easy_strerror(res));
       goto cleanup2;
    }

    int result;
    char buf[MAXBUFSIZE];
    char *p = chunk.memory;

    do {
       memset(buf, 0, sizeof(buf));
       p = split(p, '\n', buf, sizeof(buf)-1, &result);

       if(*buf == '\0') continue;

       char *q = strcasestr(buf, " exists");
       if(q){
          *q = '\0';
          q = strrchr(buf, ' ');
          if(q) {
             q++;
             n_messages = atol(q);
          }
          break;
       }

    } while(p);

cleanup2:
   free(chunk.memory);
   return n_messages;
}

static CURLcode send_imap_command(CURL *curl, struct data *data, const char *url, struct MemoryStruct *chunk, const char *command){
   curl_easy_reset(curl);
   curl_easy_setopt(curl, CURLOPT_URL, url);
   curl_easy_setopt(curl, CURLOPT_USERNAME, data->import->username);
   curl_easy_setopt(curl, CURLOPT_PASSWORD, data->import->password);
   curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, callback);
   curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)chunk);
   curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, command);

   SSL_SETUP(curl, data);

   return curl_easy_perform(curl);
}

int delete_emails_from_imap(CURL *curl, struct data *data, const char *url, int *seq_nums, int count){
   CURLcode res;
   struct MemoryStruct chunk;
   char command[MAXBUFSIZE];
   int offset = 0;
   int i = 0;

   if(count <= 0) return 0;

   chunk.memory = malloc(1);
   chunk.written_size = 0;
   chunk.size = 0;

   // Build and send STORE commands in batches to avoid buffer overflow
   // Reserve space for "STORE " prefix (6) and " +FLAGS (\Deleted)" suffix (18) plus safety margin
   const int max_offset = sizeof(command) - 32;

   offset = snprintf(command, sizeof(command), "STORE ");

   for(i = 0; i < count; i++){
      int needed = snprintf(NULL, 0, "%s%d", (offset > 6) ? "," : "", seq_nums[i]);

      if(offset + needed >= max_offset){
         // Buffer full, send current batch
         snprintf(command + offset, sizeof(command) - offset, " +FLAGS (\\Deleted)");

         res = send_imap_command(curl, data, url, &chunk, command);
         if(res != CURLE_OK){
            fprintf(stderr, "Failed to mark messages as deleted: %s\n", curl_easy_strerror(res));
            free(chunk.memory);
            return -1;
         }

         // Start new batch
         offset = snprintf(command, sizeof(command), "STORE ");
      }

      // Add sequence number to current batch
      if(offset > 6) offset += snprintf(command + offset, sizeof(command) - offset, ",");
      offset += snprintf(command + offset, sizeof(command) - offset, "%d", seq_nums[i]);
   }

   // Send remaining batch
   if(offset > 6){
      snprintf(command + offset, sizeof(command) - offset, " +FLAGS (\\Deleted)");

      res = send_imap_command(curl, data, url, &chunk, command);
      if(res != CURLE_OK){
         fprintf(stderr, "Failed to mark messages as deleted: %s\n", curl_easy_strerror(res));
         free(chunk.memory);
         return -1;
      }
   }

   // Now expunge to permanently remove the deleted messages
   res = send_imap_command(curl, data, url, &chunk, "EXPUNGE");
   if(res != CURLE_OK){
      fprintf(stderr, "Failed to expunge deleted messages: %s\n", curl_easy_strerror(res));
      free(chunk.memory);
      return -1;
   }

   if(data->quiet == 0) printf("Deleted %d messages from server\n", count);

   free(chunk.memory);
   return 0;
}

static size_t write_to_fd(void *contents, size_t size, size_t nmemb, void *userp){
   size_t realsize = size * nmemb;
   size_t left = realsize;
   char *p = (char *)contents;
   int fd = *(int *)userp;

   while(left > 0){
      ssize_t n = write(fd, p, left);
      if(n <= 0) return 0;
      p += n;
      left -= n;
   }

   return realsize;
}

/*
 * URL parameter that addresses a message by its sequence number. libcurl
 * 7.62.0 introduced ;MAILINDEX= for this and turned ;UID= into a real UID
 * ("UID FETCH"). Older versions reject ;MAILINDEX= as malformed, but there
 * ;UID= still sends "FETCH n", i.e. the sequence number. Checked at runtime,
 * since the libcurl in use may be newer or older than the headers.
 */
static const char *seq_url_param(void){
   curl_version_info_data *info = curl_version_info(CURLVERSION_NOW);

   if(info && info->version_num >= 0x073e00) return "MAILINDEX";

   return "UID";
}

/*
 * Download a message by its sequence number via the URL, so libcurl
 * delivers the message as body data. A custom "FETCH n BODY[]" request
 * makes libcurl treat the whole response as headers, which fails with
 * CURLE_RECV_ERROR once a message exceeds libcurl's header size limit
 * (300 kB).
 */
int download_email(CURL *curl, struct data *data, const char *url, int seq_num, const char *output_path){
   char seq_url[SMALLBUFSIZE];
   struct stat st;
   CURLcode res;
   int fd;

   snprintf(seq_url, sizeof(seq_url), "%s/;%s=%d", url, seq_url_param(), seq_num);

   fd = open(output_path, O_CREAT|O_EXCL|O_WRONLY, S_IRUSR|S_IWUSR|S_IRGRP);
   if(fd == -1){
      fprintf(stderr, "Failed to open %s\n", output_path);
      return -1;
   }

   curl_easy_reset(curl);
   curl_easy_setopt(curl, CURLOPT_URL, seq_url);
   curl_easy_setopt(curl, CURLOPT_USERNAME, data->import->username);
   curl_easy_setopt(curl, CURLOPT_PASSWORD, data->import->password);
   curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_fd);
   curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&fd);

   SSL_SETUP(curl, data);

   res = curl_easy_perform(curl);

   fsync(fd);
   close(fd);

   if(res != CURLE_OK || stat(output_path, &st) != 0 || st.st_size == 0){
      fprintf(stderr, "Failed to download message %d: %s\n", seq_num, res != CURLE_OK ? curl_easy_strerror(res) : "empty message");
      unlink(output_path);
      return -1;
   }

   return 0;
}

static void remove_batch_dir(const char *dir){
   char path[SMALLBUFSIZE];
   struct dirent *de;
   DIR *d;

   d = opendir(dir);
   if(!d) return;

   while((de = readdir(d))){
      if(strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
      snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
      unlink(path);
   }

   closedir(d);
   rmdir(dir);
}


int import_from_imap_server(struct session_data *sdata, struct data *data, struct counters *counters, struct config *cfg){
   CURL *curl;
   CURLcode global_init;

   global_init = curl_global_init(CURL_GLOBAL_DEFAULT);
   if(global_init != CURLE_OK){
      fprintf(stderr, "Curl global init failed\n");
      return 1;
   }

   curl = curl_easy_init();
   if(!curl){
      fprintf(stderr, "Curl init failed\n");
      curl_global_cleanup();
      return 1;
   }

   int check_skip_list = 0;
   if(data->import->skiplist && strlen(data->import->skiplist) > 0) check_skip_list = 1;

   struct FolderList *folders = list_folders_curl(curl, data);
   if(folders){
      uint64 total_counter = 0;

      for(size_t i=0; i<folders->count; i++){

         if(check_skip_list){
            char puf[SMALLBUFSIZE];
            snprintf(puf, sizeof(puf)-1, "%s,", folders->folders[i]);
            if(strstr(data->import->skiplist, puf)){
               if(data->quiet == 0) printf("SKIPPING FOLDER: %s\n", folders->folders[i]);
               continue;
            }
         }

         int n = examine_imap_folder(curl, data, folders->folders[i]);
         if(data->quiet == 0) printf("Folder %s has %d messages\n", folders->folders[i], n);
         if(n > 0){
            char url[SMALLBUFSIZE];
            char *q = folders->folders[i];
            if(*q == '"'){
               q++;
               *(q + strlen(q)-1) = '\0';
            }
            char *folder_name = url_encode(q);
            if(!folder_name) continue;
            snprintf(url, sizeof(url), "%s/%s", data->import->server, folder_name);
            free(folder_name);

            // Download each folder into its own directory, so the import
            // result covers exactly these messages and no leftovers.
            char batch_dir[SMALLBUFSIZE];
            snprintf(batch_dir, sizeof(batch_dir), "imap-%d-XXXXXX", (int)getpid());
            if(!mkdtemp(batch_dir)){
               fprintf(stderr, "Failed to create a download directory for %s\n", folders->folders[i]);
               continue;
            }

            int download_only = data->import->download_only == 1;
            int delete_after = data->import->remove_after_import == 1 && !download_only;

            // Downloaded messages: sequence number and file number. Needed to
            // tell afterwards which of them were imported.
            int *seq_nums = NULL;
            uint64 *file_nums = NULL;
            int downloaded = 0;
            if(delete_after){
               seq_nums = malloc(n * sizeof(int));
               file_nums = malloc(n * sizeof(uint64));
               if(!seq_nums || !file_nums){
                  fprintf(stderr, "Failed to allocate memory for deletion tracking, keeping all messages on the server\n");
                  free(seq_nums);
                  free(file_nums);
                  seq_nums = NULL;
                  file_nums = NULL;
               }
            }

            for(int j=1; j<=n; j++) {
               char output_path[SMALLBUFSIZE];
               total_counter++;
               snprintf(output_path, sizeof(output_path), "%s/%llu.eml", batch_dir, total_counter);

               if(download_email(curl, data, url, j, output_path) == 0) {
                  if(seq_nums){
                     seq_nums[downloaded] = j;
                     file_nums[downloaded] = total_counter;
                  }
                  downloaded++;
               } else {
                  fprintf(stderr, "Failed to download email %d from %s\n", j, folders->folders[i]);
               }

               // Import every downloaded 1000 messages
               if(!download_only && total_counter % 1000 == 0){
                  import_from_maildir(sdata, data, batch_dir, counters, cfg);
               }
            }

            // -o only downloads: nothing is imported, deleted or cleaned up.
            if(download_only){
               printf("Downloaded %d messages from %s to %s/\n", downloaded, q, batch_dir);
               free(seq_nums);
               free(file_nums);
               continue;
            }

            // Import the rest
            import_from_maildir(sdata, data, batch_dir, counters, cfg);

            // With -r, import_from_maildir() removes every file it did not fail
            // on: imported, duplicate or discarded. A file still present means
            // that message failed, so it stays on the server and the others go.
            if(seq_nums){
               int delete_count = 0;

               for(int k=0; k<downloaded; k++){
                  char path[SMALLBUFSIZE];
                  struct stat st;

                  snprintf(path, sizeof(path), "%s/%llu.eml", batch_dir, file_nums[k]);
                  if(stat(path, &st) != 0) seq_nums[delete_count++] = seq_nums[k];
               }

               if(delete_count < downloaded){
                  fprintf(stderr, "Keeping %d message(s) in %s on the server after import errors\n", downloaded - delete_count, q);
               }

               if(delete_count > 0 && delete_emails_from_imap(curl, data, url, seq_nums, delete_count) != 0){
                  fprintf(stderr, "Failed to delete messages from %s\n", folders->folders[i]);
               }
            }

            remove_batch_dir(batch_dir);

            free(seq_nums);
            free(file_nums);
         }
      }

      free_folder_list(folders);
      if(folders){
         free(folders);
      }

   } else {
      fprintf(stderr, "No imap folders found\n");
   }

   curl_easy_cleanup(curl);
   curl_global_cleanup();

   data->import->status = 2;

   return 0;
}
