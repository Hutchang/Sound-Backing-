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
    struct node* prev;
    struct node* next;
    struct node* shared;
    struct node* next_shared;
    struct node* prev_shared;
    struct node* shared_before;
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

struct node* init_node(){
    struct node* n = (struct node*)malloc(sizeof(struct node));
    n-> audio_data = (int16_t*)malloc(sizeof(int16_t) * 1);

    n -> prev = NULL;
    n -> next = NULL;
    n -> shared = NULL;
    n -> next_shared = NULL;
    n -> prev_shared = NULL;
    n -> shared_before = NULL;
    n -> child = NULL;
    n -> num_shared = 0;
    n -> num_child = 0;
    n -> data_size = 0;

    return n;
}

// Initialize a new sound_seg object
struct sound_seg* tr_init() {
    struct sound_seg  *track = (struct sound_seg*)malloc(sizeof(struct sound_seg));
    struct node* n = init_node();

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
     while(cur){
        if(cur->shared){
            struct node* cur_shared = cur->shared;
            while(cur_shared){
                if(cur_shared->data_size > 0){
                    counter++;
                }
                counter += cur_shared->data_size;
                
                cur_shared = cur_shared->next_shared;
            }
        }
        counter += cur->data_size;
        if(cur->data_size > 0){
            counter++;
        } //come back to check this
        
        cur = cur->next;
    }
    if(counter > 0){
       counter--; 
    }
    
    return counter;

}

void identify_node(struct sound_seg* track, size_t target, 
                struct node** n, struct node** prev, 
                size_t* shared_flag, size_t* offset){
    *n = track->head;
    *prev = NULL;
    size_t sum = 0;
    while (*n){
        if (sum + (*n)->data_size >= target) break;
        else if((*n)!=track->head && sum + 1 + (*n)->data_size >= target ) break;
            
        if(*prev != NULL || *shared_flag == 1){
            sum++;
        }
        sum += (*n)->data_size;
            
        if (*shared_flag == 1 && !(*n)->next_shared){
            *n = (*prev) ? (*prev)->next : NULL;
            *shared_flag = 0;
        } 
        else if (*shared_flag == 1){
            (*n) = (*n)->next_shared;
        } 
        else if ((*n)->shared != NULL){
            *prev = *n;
            *n = (*n)->shared;
            *shared_flag = 1;
        } 
        else{
            *prev = *n;
            *n = (*n)->next;
        }
    }

    *offset = target - sum;

}

// Read len elements from position pos into dest
void tr_read(struct sound_seg* track, int16_t* dest, size_t pos, size_t len) {
    if(track->num_nodes >= 1){
        struct node* cur = NULL;
        struct node* prev = NULL;
        size_t shared_flag = 0;
        size_t sum = 0;
        size_t copied = 0;
        size_t offset = 0;

        identify_node(track, pos, &cur, &prev, &shared_flag, &offset);
        if (!cur || cur->data_size == 0) return;


        for (size_t i = offset; i < (cur->data_size + 1) && copied < len; i++) {
            dest[copied++] = cur->audio_data[i];
        }

            while(copied < len){
                if (shared_flag == 1) {
                    if (!cur->next_shared){
                        prev = prev;
                        cur = prev->next;
                        shared_flag = 0;
                    } 
                    else{
                        prev = prev;
                        cur = cur->next_shared;
                    }
                } 
                else if (cur->shared != NULL){
                    prev = cur;
                    cur = cur->shared;
                    shared_flag = 1;
                } 
                else{
                    prev = cur;
                    cur = cur->next;
                }
    
                if (!cur) break;
    
                int16_t* data = cur->audio_data;
                for (size_t i = 0; i < (cur->data_size + 1) && copied < len; i++) {
                    dest[copied++] = data[i];
                }
            }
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
    else if(track->num_nodes > 1){
        struct node* cur = track->head;
        struct node* prev = NULL;
        size_t shared_flag = 0;
        size_t sum = 0;
        size_t copied = 0;
        size_t offset = 0;

        identify_node(track, pos, &cur, &prev, &shared_flag, &offset);

        if(cur->data_size != 0){
            for (size_t i = offset; i < (cur->data_size + 1) && copied < len; i++) {
                (cur->audio_data)[i] = src[copied++];
            }
        }
        

        while(copied < len){
            if (shared_flag == 1) {
                if (cur->next_shared == NULL){
                    prev = prev;
                    cur = prev->next;
                    shared_flag = 0;
                } 
                else if (cur->next_shared != NULL){
                    prev = prev;
                    cur = cur->next_shared;
                }
            } 
            else if (cur->shared != NULL){
                prev = cur;
                cur = cur->shared;
                shared_flag = 1;
            } 
            else{
                prev = cur;
                cur = cur->next;
            }

            if(cur == NULL && prev->shared != NULL){
                struct node* n = init_node();
                n->data_size = len - copied - 1;
                n->audio_data = malloc(sizeof(int16_t) * (n->data_size + 1));
                for(int i = 0; i < n->data_size + 1; i++){
                    (n->audio_data)[i] = src[copied++];
                }
                (track->num_nodes)++;
                n->prev = prev;
                prev->next = n;
                break;
            }

            else if(cur == NULL && prev->shared == NULL){
                size_t old_size = prev->data_size;
                prev->data_size = pos + len - copied;
                prev->audio_data = realloc(prev->audio_data, sizeof(int16_t)*(prev->data_size + 1));
                cur = prev;
                for(size_t i = old_size; i < prev->data_size + 1 && copied < len; i++){
                    *((prev->audio_data)+ i) = src[copied++];
                }
                break;
            }
    
            int16_t* data = cur->audio_data;
            for (size_t i = 0; i < cur->data_size + 1 && copied < len; i++) {
                data[i] = src[copied++];
            }
        }
    }
}

// Delete a range of elements from the track
bool tr_delete_range(struct sound_seg* track, size_t pos, size_t len) {

    struct node* cur = NULL;
    struct node* prev = NULL;
    size_t shared_flag = 0;
    size_t deleted = 0;
    size_t offset = 0;

    struct node* final_node = NULL;
    struct node* second_last = NULL;
    size_t final_share_flag = 0;
    size_t ig_off = 0;

    identify_node(track, pos, &cur, &prev, &shared_flag, &offset);

    identify_node(track, pos + len, &final_node, &second_last, &final_share_flag, &ig_off);

    struct node* check = cur;
    struct node* prev_check = NULL;

    while(check != final_node){
        if(check->child != NULL){
            return false;
        }
        if (shared_flag == 1) {
            if (check->next_shared == NULL){
                check = prev_check->next;
                shared_flag = 0;
            } 
            else if (check->next_shared != NULL){
                check = check->next_shared;
            }
        } 
        else if (check->shared != NULL){
            prev_check = check;
            check = check->shared;
            shared_flag = 1;
        } 
        else{
            prev_check = check;
            check = check->next;
        }
    }

    if(final_node->child != NULL){
        return false;
    }

    // need to check if any nodes in the section are parents

    if(len < cur->data_size - offset){
        // will need to be changed with tr_insert restrictions
        for(int i = offset; i + len < cur->data_size; i++){
            cur->audio_data[i] = cur->audio_data[len+i];
        }
        cur->data_size -= len;
        cur->audio_data = realloc(cur->audio_data, sizeof(int16_t)*(cur->data_size + 1));
        return true;
    }

    else{
        int freed_flag = 0;
        cur->audio_data = realloc(cur->audio_data, sizeof(int16_t)*(offset + 1)); // might need to chnage this + 1
        deleted += cur->data_size - offset;
        cur->data_size = offset;

        while(deleted < len){
            if (shared_flag == 1 && !cur->next_shared){
                if(freed_flag == 1){
                    deleted += cur->data_size;
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                cur = prev->next;
                shared_flag = 0;
            } 
            else if (shared_flag == 1){
                struct node* next = cur->next_shared;
                if(freed_flag == 1){
                    deleted += cur->data_size;
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                cur = next;
            } 
            else if (cur->shared != NULL){
                struct node* next = cur->shared;
                if(freed_flag == 1){
                    deleted += cur->data_size;
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                else{
                    prev = cur; 
                }
                cur = next;
                shared_flag = 1;
            } 
            else{
                struct node* next = cur->next;
                if(freed_flag == 1){
                    deleted += cur->data_size;
                    free(cur->audio_data);
                    free(cur);
                    freed_flag = 0;
                }
                else{
                    prev = cur;
                }
                cur = next;
            }

            if(deleted >= len){
                break;
            }

            if(len - deleted > cur->data_size){
                if(shared_flag ==  1 && cur == prev->shared){
                    prev->shared = cur->next_shared; // could cause some errors
                    if(cur->next_shared){
                        cur->next_shared->prev_shared = NULL;
                    }
                }
                else if (shared_flag == 1){
                    if (cur->prev_shared) cur->prev_shared->next_shared = cur->next_shared;
                    if (cur->next_shared) cur->next_shared->prev_shared = cur->prev_shared;
                }
                if(cur->next) (cur->next)->prev = cur->prev;
                if(cur->prev) cur->prev->next = cur->next;
                if (track->head == cur) track->head = cur->next;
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

        return true;
    }

    return true;
}

// Returns a string containing <start>,<end> ad pairs in target
char* tr_identify(struct sound_seg* target, struct sound_seg* ad){

    size_t target_len = tr_length(target);
    size_t ad_len = tr_length(ad);

    if (ad_len == 0 || ad_len > target_len) return strdup("");

    int16_t* target_data = malloc(sizeof(int16_t) * (target_len + 1));
    int16_t* ad_data = malloc(sizeof(int16_t) * (ad_len + 1));

    if (!target_data || !ad_data) return strdup("");

    tr_read(target, target_data, 0, target_len);
    tr_read(ad, ad_data, 0, ad_len);

    double zero_lag = 0;
    for (size_t i = 0; i < ad_len; i++) {
        zero_lag += (double)ad_data[i] * (double)ad_data[i];
    }

    char* result = malloc(1);
    result[0] = '\0';
    size_t capacity = 1;
    size_t length = 0;

    for (size_t i = 0; i + ad_len + 1 <= target_len; ) {
        double cross_cor = 0;
        for (size_t j = 0; j < ad_len; j++) {
            cross_cor += (double)target_data[i + j] * (double)ad_data[j];
        }

        double similarity = cross_cor / zero_lag;

        if (similarity >= 0.95) {
            char line[32];
            int line_len = snprintf(line, sizeof(line), "%zu,%zu\n", i, i + ad_len - 1);

            if (length + line_len + 1 > capacity) {
                capacity = (capacity + line_len + 1) * 2;
                char* new_result = realloc(result, capacity);
                if (!new_result) {
                    free(result);
                    free(target_data);
                    free(ad_data);
                    return strdup("");
                }
                result = new_result;
            }

            memcpy(result + length, line, line_len);
            length += line_len;
            result[length] = '\0';
            i += ad_len;
        } else {
            i++;
        }
    }

    free(target_data);
    free(ad_data);

    if(length > 0){
        result[length - 1] = '\0';
    }
    return result;

}


// Insert a portion of src_track into dest_track at position destpos
void tr_insert(struct sound_seg* src_track, struct sound_seg* dest_track, size_t destpos, size_t srcpos, size_t len) {

    struct node* dest_split = NULL;
    struct node* dest_prev = NULL;
    size_t dest_shared_flag = 0;
    size_t dest_offset = 0;

    identify_node(dest_track, destpos, &dest_split, &dest_prev, &dest_shared_flag, &dest_offset);
    
    
    
    //splitting the dest_node
    struct node* dest_left = init_node();
    struct node* dest_right = init_node();

    if(dest_offset == 0){
        free(dest_left->audio_data);
        free(dest_left);
        free(dest_right->audio_data);
        free(dest_right); 
    }

    else{
        dest_left->data_size = (dest_offset > 0) ? (dest_offset - 1) : 0;
        dest_right->data_size = dest_split->data_size - dest_offset;

        dest_left->audio_data = realloc(dest_left->audio_data, sizeof(int16_t)*(dest_left->data_size + 1));
        dest_right->audio_data = realloc(dest_right->audio_data, sizeof(int16_t)*(dest_right->data_size + 1));

        memcpy(dest_left->audio_data, dest_split->audio_data, sizeof(int16_t) * (dest_left->data_size + 1));
        memcpy(dest_right->audio_data, dest_split->audio_data + dest_offset, sizeof(int16_t) * (dest_right->data_size + 1));

        dest_left->next = dest_right;
        dest_right->next = dest_split->next;

        dest_left->prev = dest_split->prev;
        dest_right->prev = dest_left;

        if(dest_left->prev){
            dest_left->prev->next = dest_left;
        }
        if(dest_right->next){
            dest_right->next->prev = dest_right;
        }

        dest_right->shared = dest_split->shared;
        if(dest_split->shared){
            dest_split->shared->child = dest_right;
        }
        
        if(dest_track->head == dest_split){
            dest_track->head = dest_left;
        }
        dest_track->num_nodes++;
    }

    struct node* src_split = NULL;
    struct node* src_prev = NULL;
    size_t src_shared_flag = 0;
    size_t src_offset = 0;

    identify_node(src_track, srcpos, &src_split, &src_prev, &src_shared_flag, &src_offset);

    // if(src_offset == 0){
    //     struct node* middle = init_node();
    //     struct node* right = init_node();

    //     size_t middle_size = len - 1;
    //     size_t right_size = src_split->data_size - len;

    //     middle->data_size = middle_size;
    //     middle->audio_data = realloc(middle->audio_data,sizeof(int16_t) * (middle_size + 1));
    //     memcpy(middle->audio_data, src_split->audio_data, sizeof(int16_t) * (middle_size + 1));

    //     right->data_size = right_size;
    //     right->audio_data = realloc(right->audio_data, sizeof(int16_t) * (right_size + 1));
    //     memcpy(right->audio_data, src_split->audio_data + len, sizeof(int16_t) * (right_size + 1));
    // }

    //splitting the src node
    if(src_offset + len <= src_split->data_size + 1){
        struct node* left = init_node();
        struct node* middle = init_node();
        struct node* right = init_node();

        size_t left_size = src_offset - 1;
        size_t middle_size = len - 1;
        size_t right_size = src_split->data_size - (src_offset + len);

        left->data_size = left_size;
        left->audio_data = realloc(left->audio_data, sizeof(int16_t) * (left_size + 1));
        memcpy(left->audio_data, src_split->audio_data, sizeof(int16_t) * (left_size + 1));

        middle->data_size = middle_size;
        middle->audio_data = realloc(middle->audio_data,sizeof(int16_t) * (middle_size + 1));
        memcpy(middle->audio_data, src_split->audio_data + src_offset, sizeof(int16_t) * (middle_size + 1));

        right->data_size = right_size;
        right->audio_data = realloc(right->audio_data, sizeof(int16_t) * (right_size + 1));
        memcpy(right->audio_data, src_split->audio_data + src_offset + len, sizeof(int16_t) * (right_size + 1));

        left->next = middle;
        middle->next = right;
        right->next = src_split->next;

        left->prev = src_split->prev;
        middle->prev = left;
        right->prev = middle;

        if(left->prev){
            left->prev->next = left;
        }
        if(right->next){
            right->next->prev = right;
        }


        left->child = dest_left;
        middle->child = dest_left;
        right->child = dest_left;

        if(dest_offset == 0){
            dest_prev->shared = middle;
        }
        else{
            dest_left->shared = middle;
        }
        
    
        if(src_track->head == src_split){
            src_track->head = left;
        }
        src_track->num_nodes += 2;

    }
    //splitting src track when srcpos to srcpos + len covers multiple nodes
    else{
        struct node* src_end = NULL;
        struct node* src_end_prev = NULL;
        size_t src_end_shared_flag = 0;
        size_t src_end_offset = 0;

        identify_node(src_track, srcpos + len, &src_end, &src_end_prev, &src_end_shared_flag, &src_end_offset);


        // struct node* src_split = NULL;
        // struct node* src_prev = NULL;
        // size_t src_shared_flag = 0;
        // size_t src_offset = 0;

        struct node* start_left = init_node();
        struct node* start_right = init_node();
        struct node* end_left = init_node();
        struct node* end_right = init_node();

        start_left->data_size = src_offset - 1;
        start_right->data_size = src_split->data_size - src_offset;
        end_left->data_size = src_end_offset - 1;
        end_right->data_size = src_end->data_size - src_end_offset;

        start_left->audio_data = realloc(start_left->audio_data, sizeof(int16_t) * (start_left->data_size + 1));
        memcpy(start_left->audio_data, src_split->audio_data, sizeof(int16_t) * (start_left->data_size + 1));

        start_right->audio_data = realloc(start_right->audio_data, sizeof(int16_t) * (start_right->data_size + 1));
        memcpy(start_right->audio_data, src_split->audio_data + src_offset, sizeof(int16_t) * (start_right->data_size + 1));

        end_left->audio_data = realloc(end_left->audio_data, sizeof(int16_t) * (end_left->data_size + 1));
        memcpy(end_left->audio_data, src_end->audio_data, sizeof(int16_t) * (end_left->data_size + 1));

        end_right->audio_data = realloc(end_right->audio_data, sizeof(int16_t) * (end_right->data_size + 1));
        memcpy(end_right->audio_data, src_end->audio_data + src_end_offset, sizeof(int16_t) * (end_right->data_size + 1));

        start_left->next = start_right;
        start_right->next = src_split->next;

        if(src_split->next){
            src_split->next->prev = start_right;
        }
        

        end_left->next = end_right;
        end_right->next = src_end->next;

        if(src_end->next){
            end_right->next->prev = end_right;
        }
        
        start_left->prev = src_split->prev;
        start_right->prev = start_left;
        end_left->prev = src_end->prev;
        end_right->prev = end_left;

        if(src_end->prev){
            end_left->prev->next = end_left;
        }
        
        if(src_split->prev){
            start_left->prev->next = start_left;
        }
        if(src_split == src_track->head){
            src_track->head = start_left;
        }

        if(src_end_prev == src_split){
            start_right->next = end_left;
            end_left->prev = start_right;
        }

        struct node* cur = start_right;
        struct node* prev_share = NULL;

        
        while (true) {
            if (cur == end_right) {
                cur->next_shared = NULL;
                break;
            }
            cur->prev_shared = prev_share;
            if (prev_share) prev_share->next_shared = cur;

            prev_share = cur;
            cur = cur->next;
        }

        dest_left->shared = start_right;
        dest_track->num_nodes+=3;

        free(src_end->audio_data);
        free(src_end);


    }




    // need to split src_track into 3
    // need to split dest_track at destpos 

    /*
    CASES FOR DEST_TRACK:
    1. inserting into regular node
    2. inserting into shared node

    CASES FOR SRC_TRACK:
    1. srcpos and srcpos + len are within the same node
    2. srcpos and srcpos + len are between more than 1 regular node
    3. srcpos and srcpos + len are within an already shared node
    4. srcpos and srcpos + len are between more than 1 shared and/or non-shared nodes
    

    dest_track only has to be split in two

    src_track is split into at least 3, middle segment could be multiple nodes end segements will be there own node

    could make a will loop to collect all the nodes in the middle segment 

    just a counter + a starting node  


    KEEP MIDDLE SEGEMENT THE SAME
    

    will need to update start and end node


    will need and EDGE CASE FOR INSERT = 0:
                UNSURE


    
    */

    free(dest_split->audio_data);
    free(src_split->audio_data);
    free(dest_split);
    
    free(src_split);
    
    
    
}
