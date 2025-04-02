#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#define BPS 16
#define SR 8000


struct sound_seg {
    struct node* head;
    size_t num_nodes;
};

struct node {
    struct node* next;
    struct node* shared;
    struct node* child;
    short num_shared;
    short num_child;
    int16_t* audio_data;
    size_t data_size;

};

// Load a WAV file into buffer
void wav_load(const char* filename, int16_t* dest){
    FILE* file = fopen(filename, "rb");

    // Skip the WAV header (44 bytes)
    fseek(file, 44, SEEK_SET);

    // Read the audio data (16-bit samples, mono, 8000Hz)
    size_t samples_read;
    while ((samples_read = fread(dest, sizeof(int16_t), 1024, file)) > 0) {
        dest += samples_read;
    }

    fclose(file);
}

// Create/write a WAV file from buffer
void wav_save(const char* fname, int16_t* src, size_t len){
    FILE *file = fopen(fname, "wb");

    // WAVE Header Data

    unsigned char chunkID[] = {'R', 'I', 'F', 'F'};
    fwrite(chunkID, 1, 4, file);  

    uint32_t chunksize = len*sizeof(int16_t) + 36;
    fwrite(&chunksize, 4, 1, file); 

    unsigned char format[] = {'W', 'A', 'V', 'E'};
    fwrite(format, 1, 4, file);  


    unsigned char subchunk1ID[] = {'f', 'm', 't', ' '}; 
    fwrite(subchunk1ID, 1, 4, file);  

    uint32_t subchunk1Size = 16; 
    fwrite(&subchunk1Size, 4, 1, file);  

    uint16_t audio_format = 1; 
    fwrite(&audio_format, 2, 1, file); 

    uint16_t chan_num = 1; 
    fwrite(&chan_num, 2, 1, file);  

    uint32_t sample_rate = 8000; 
    fwrite(&sample_rate, 4, 1, file);  

    uint32_t byte_rate = sample_rate * 16 * chan_num / 8; 
    fwrite(&byte_rate, 4, 1, file);  

    uint16_t block_align = chan_num * 16 / 8; 
    fwrite(&block_align, 2, 1, file);  

    uint16_t bps = 16; 
    fwrite(&bps, 2, 1, file);  

    unsigned char subchunk2ID[] = {'d', 'a', 't', 'a'};  
    fwrite(subchunk2ID, 1, 4, file);  

    uint32_t subchunk2Size = len * 2;
    fwrite(&subchunk2Size, 4, 1, file);

    fwrite(src, 2, len, file);

    fclose(file);
}

// Initialize a new sound_seg object
struct sound_seg* tr_init() {
    struct sound_seg  *track = (struct sound_seg*)malloc(sizeof(struct sound_seg));
    struct node* n = (struct node*)malloc(sizeof(struct node));
    n-> audio_data = (int16_t*)malloc(sizeof(int16_t) * 1);

    n -> next = NULL;
    n -> shared = NULL;
    n -> child = NULL;
    n -> num_shared = 0;
    n -> num_child = 0;
    n -> data_size = 0;

    track -> head = n;
    track -> num_nodes = 1;
    return track;
}

// Destroy a sound_seg object and free all allocated memory
void tr_destroy(struct sound_seg* obj) {
    struct node *current = obj->head;
    while (current) {
        struct node *next = current->next;
        free(current->audio_data);
        current->audio_data = NULL;
        free(current);
        current = next;
    }
    free(obj);
}

// Return the length of the segment
size_t tr_length(struct sound_seg* seg) {
    struct node* cur = seg->head;
    int counter = 0;
     while(cur != NULL){
        if(cur->num_shared > 0){
            size_t count_shared = 0;
            struct node* n = cur->shared;
            while(count_shared < cur->num_shared){
                counter += n->data_size;
                counter++;
                n = n->next;
                count_shared++;
            }
        }
        counter += cur->data_size;
        counter++;
        cur = cur->next;
    }
    counter--;
    return counter;

}

// Read len elements from position pos into dest
void tr_read(struct sound_seg* track, int16_t* dest, size_t pos, size_t len) {
    if(track->num_nodes == 1){
        int16_t *data = (track -> head)->audio_data;
        for(size_t i = 0; i < len; i++){
            *(dest + i) = *(data + i + pos);
        } 
    }
    else if(track->num_nodes >= 1){
        struct node* cur = track -> head;
        struct node* prev = NULL;
        size_t shared_flag = 0;
        size_t count_shared = 0;
        size_t sum = 0;
        size_t copied = 0;

        while(sum <= pos){
            if(sum + (cur->data_size) >= pos){
                break;
            }
            else{
                sum += (cur->data_size);
                if(prev != NULL || shared_flag == 1){
                    sum++;
                }
                if(shared_flag == 1){
                    if(count_shared >= prev->num_shared){
                        prev = prev;
                        cur = prev->next;
                        shared_flag = 0;
                        count_shared = 0;
                    }
                    else if (count_shared < prev->num_shared){
                        prev = prev;
                        cur = cur->next;
                        count_shared++;
                    }
                }
                else if((cur->shared) != NULL){
                    prev = cur;
                    cur = cur->shared;
                    shared_flag = 1;
                    count_shared = 1;
                }
                else if(cur->shared == NULL){
                    prev = cur;
                    cur = cur->next;
                }
            }
        }


        for (size_t i = (pos - sum); i < cur->data_size && copied < len; i++) {
            dest[copied++] = cur->audio_data[i];
        }

            while(copied < len){
                if (shared_flag == 1) {
                    if (count_shared >= prev->num_shared){
                        prev = prev;
                        cur = prev->next;
                        shared_flag = 0;
                        count_shared = 0;
                    } 
                    else{
                        prev = prev;
                        cur = cur->next;
                        count_shared++;
                    }
                } 
                else if (cur->shared != NULL){
                    prev = cur;
                    cur = cur->shared;
                    shared_flag = 1;
                    count_shared = 1;
                } 
                else{
                    prev = cur;
                    cur = cur->next;
                }
    
                if (!cur) break;
    
                int16_t* data = cur->audio_data;
                for (size_t i = 0; i < cur->data_size && copied < len; i++) {
                    dest[copied++] = data[i];
                }
            }
        //}
    }
}

// Write len elements from src into position pos
void tr_write(struct sound_seg* track, int16_t* src, size_t pos, size_t len) {
    if(track->num_nodes == 1){
        if(pos + len > (track->head)->data_size && len > 0){
            (track-> head)->data_size = pos + len;
            (track->head)->audio_data = realloc((track->head)->audio_data, sizeof(int16_t)*((track->head)->data_size + 1));
        }
        if(len > 0){
            for(size_t i = 0; i < len; i++){
                *(((track->head)->audio_data) + pos + i) = *(src + i);
            }
        }
    }
    else{
        struct node* cur = track -> head;
        struct node* prev = NULL;
        size_t shared_flag = 0;
        size_t count_shared = 0;
        size_t sum = 0;
        size_t copied = 0;

        while(sum <= pos){
            if(sum + (cur->data_size) >= pos){
                break;
            }
            else{
                sum += (cur->data_size);
                if(prev != NULL || shared_flag == 1){
                    sum++;
                }
                if(shared_flag == 1){
                    if(count_shared >= prev->num_shared){
                        prev = prev;
                        cur = prev->next;
                        shared_flag = 0;
                        count_shared = 0;
                    }
                    else if (count_shared < prev->num_shared){
                        prev = prev;
                        cur = cur->next;
                        count_shared++;
                    }
                }
                else if((cur->shared) != NULL){
                    prev = cur;
                    cur = cur->shared;
                    shared_flag = 1;
                    count_shared = 1;
                }
                else if(cur->shared == NULL){
                    prev = cur;
                    cur = cur->next;
                }
            }
        }
        for (size_t i = (pos - sum); i < cur->data_size && copied < len; i++) {
            (cur->audio_data)[i] = src[copied++];
        }
        

        while(copied < len){
            if (shared_flag == 1) {
                if (count_shared >= prev->num_shared){
                    prev = prev;
                    cur = prev->next;
                    shared_flag = 0;
                    count_shared = 0;
                } 
                else{
                    prev = prev;
                    cur = cur->next;
                    count_shared++;
                }
            } 
            else if (cur->shared != NULL){
                prev = cur;
                cur = cur->shared;
                shared_flag = 1;
                count_shared = 1;
            } 
            else{
                prev = cur;
                cur = cur->next;
            }

            if(cur == NULL){
                struct node* n = (struct node*)malloc(sizeof(struct node));
                prev->next = n;
                n->audio_data = malloc(sizeof(int16_t) * n->data_size);
                n->data_size = len - copied;
                for(int i = 0; i < n->data_size; i++){
                    (n->audio_data)[i] = src[copied++];
                }
                (track->num_nodes)++;
                n->next = NULL;
                n->shared = NULL;
                n->child = NULL;
                n->num_child = 0;
                break;
            }
    
            int16_t* data = cur->audio_data;
            for (size_t i = 0; i < cur->data_size && copied < len; i++) {
                data[i] = src[copied++];
            }
        }
    
    }

}

// Delete a range of elements from the track
bool tr_delete_range(struct sound_seg* track, size_t pos, size_t len) {

    struct node* cur = track->head;
    struct node* prev = NULL;
    size_t shared_flag = 0;
    size_t count_shared = 0;
    size_t sum = 0;
    size_t deleted = 0;

    while (cur){
        if (sum + cur->data_size > pos) break;

        if(prev != NULL || shared_flag == 1){
            sum++;
        }
        sum += cur->data_size;

        if (shared_flag == 1 && count_shared >= prev->num_shared){
            cur = prev->next;
            shared_flag = 0;
            count_shared = 0;
        } 
        else if (shared_flag == 1){
            cur = cur->next;
            count_shared++;
        } 
        else if (cur->shared != NULL){
            prev = cur;
            cur = cur->shared;
            shared_flag = 1;
            count_shared = 1;
        } 
        else{
            prev = cur;
            cur = cur->next;
        }
    }

    int offset = pos - sum;

    if(len < cur->data_size - offset){
        // will need to be changed with tr_insert restrictions
        for(int i = offset; i + len < cur->data_size; i++){
            cur->audio_data[i] = cur->audio_data[len+i];
        }
        cur->data_size -= len;
        cur->audio_data = realloc(cur->audio_data, sizeof(int16_t)*(cur->data_size + 1));
    }

    else{
        int freed_flag = 0;
        cur->audio_data = realloc(cur->audio_data, sizeof(int16_t)*(offset + 1));
        deleted += cur->data_size - offset;
        cur->data_size = offset;

        while(deleted < len){
            if (shared_flag == 1 && count_shared >= prev->num_shared){
                if(freed_flag == 1){
                    free(cur);
                    freed_flag = 0;
                }
                cur = prev->next;
                shared_flag = 0;
                count_shared = 0;
            } 
            else if (shared_flag == 1){
                struct node* next = cur->next;
                if(freed_flag == 1){
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                cur = next;
                count_shared++;
            } 
            else if (cur->shared != NULL){
                struct node* next = cur->shared;
                if(freed_flag == 1){
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                else{
                    prev = cur; 
                }
                cur = next;
                shared_flag = 1;
                count_shared = 1;
            } 
            else{
                struct node* next = cur->next;
                if(freed_flag == 1){
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                else{
                    prev = cur;
                }
                cur = next;
            }

            if(len - deleted > cur->data_size){
                prev->next = cur->next;
                deleted += cur->data_size;
                track->num_nodes--;
                freed_flag = 1;
            }
            else{
                for(int i = 0; i < cur->data_size - (len - deleted); i++){
                    cur->audio_data[i] = cur->audio_data[i + len - deleted];
                }
                cur->data_size -= (len - deleted);
                cur->audio_data = realloc(cur->audio_data, sizeof(int16_t)*(cur->data_size + 1));
                break;
            }
        }
    }


    

    



    return true;
}

// Returns a string containing <start>,<end> ad pairs in target
char* tr_identify(struct sound_seg* target, struct sound_seg* ad){

    size_t target_total = 0;
    struct node* cur = target->head;

    while (cur) {
        if (cur->shared && cur->num_shared > 0) {
            struct node* shared_cur = cur->shared;
            for (size_t i = 0; i < cur->num_shared && shared_cur; i++) {
                target_total += shared_cur->data_size;
                target_total++;
                shared_cur = shared_cur->next;
            }
        }

        target_total += cur->data_size;
        target_total++;
        cur = cur->next;
    }
    target_total--;

    int16_t* target_flattened = malloc(sizeof(int16_t) * (target_total + 1));
    if (!target_flattened) return NULL;

    cur = target->head;
    size_t copied = 0;

    while (cur) {
        if (cur->shared && cur->num_shared > 0) {
            struct node* shared_cur = cur->shared;
            for (size_t i = 0; i < cur->num_shared && shared_cur; i++) {
                memcpy(target_flattened + copied, shared_cur->audio_data, sizeof(int16_t) * (shared_cur->data_size + 1));
                copied += shared_cur->data_size;
                copied++;
                shared_cur = shared_cur->next;
            }
        }

        memcpy(target_flattened + copied, cur->audio_data, sizeof(int16_t) * (cur->data_size + 1));
        copied += cur->data_size; 
        if(cur != target->head){
            copied++;
        }
        cur = cur->next;
    }


    size_t ad_total = 0;
    cur = target->head;

    while (cur) {
        if (cur->shared && cur->num_shared > 0) {
            struct node* shared_cur = cur->shared;
            for (size_t i = 0; i < cur->num_shared && shared_cur; i++) {
                ad_total += shared_cur->data_size;
                ad_total++;
                shared_cur = shared_cur->next;
            }
        }

        ad_total += cur->data_size;
        ad_total++;
        cur = cur->next;
    }
    ad_total--;

    int16_t* ad_flattened = malloc(sizeof(int16_t) * (ad_total + 1));
    if (!ad_flattened) return NULL;

    cur = target->head;
    copied = 0;

    while (cur) {
        if (cur->shared && cur->num_shared > 0) {
            struct node* shared_cur = cur->shared;
            for (size_t i = 0; i < cur->num_shared && shared_cur; i++) {
                memcpy(ad_flattened + copied, shared_cur->audio_data, sizeof(int16_t) * (shared_cur->data_size + 1));
                copied += shared_cur->data_size;
                copied++;
                shared_cur = shared_cur->next;
            }
        }

        memcpy(ad_flattened + copied, cur->audio_data, sizeof(int16_t) * (cur->data_size + 1));
        copied += cur->data_size; 
        if(cur != target->head){
            copied++;
        }
        cur = cur->next;
    }


    
    if (!target_flattened || !ad_flattened || ad_total == 0 || ad_total > target_total) {
        free(target_flattened);
        free(ad_flattened);
        return strdup("");
    }

    char* result = malloc(1);
    
    if (!result) {
        free(target_flattened);
        free(ad_flattened);
        return strdup("");
    }

    result[0] = '\0'; // start as empty
    size_t capacity = 1;
    size_t length = 0;
    size_t i = 0;
    int first = 1;

    while (i + ad_total <= target_total) {
        if (memcmp(&target_flattened[i], ad_flattened, sizeof(int16_t) * (ad_total + 1)) == 0) {
            char line[32];
            int added = snprintf(line, sizeof(line), "%zu,%zu", i, i + ad_total);
            if (!first){
                strcat(result, "\n");
            }
            if (length + added + 1 > capacity) {
                capacity = (capacity + added + 1);
                char* new_result = realloc(result, capacity);
                if (!new_result) {
                    free(result);
                    free(target_flattened);
                    free(ad_flattened);
                    return NULL;
                }
                result = new_result;
            }

            strcat(result + length, line);
            length += added;
            i += ad_total;
            first = 0; 
        } else {
            i++;
        }
    }

    free(target_flattened);
    free(ad_flattened);

    printf("%s", result);

    if(length != 0){
        return NULL;
    }
    return result;
}

// Insert a portion of src_track into dest_track at position destpos
void tr_insert(struct sound_seg* src_track,
            struct sound_seg* dest_track,
            size_t destpos, size_t srcpos, size_t len) {
    return;
}
