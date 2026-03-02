#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// Platform-specific threading includes
#ifdef _WIN32
    #include <windows.h>
#else
    #include <pthread.h>
#endif

#pragma pack(push, 1)
typedef struct {
    char     chunkID[4];
    uint32_t chunkSize;
    char     format[4];
    char     subchunkID[4];
    uint32_t subchunkSize;
    uint16_t audioFormat;
    uint16_t numChannels;
    uint32_t sampleRate;
    uint32_t byteRate;
    uint16_t bytePerBlock;
    uint16_t bitsPerSample;
    char     dataID[4];
    uint32_t dataSize;
} WAV_HEADER;
#pragma pack(pop)

// Thread data structure for convolution
typedef struct {
    float *input;
    int inputSize;
    float *kernel;
    int kernelSize;
    float *output;
    int channelIndex;
} ThreadData;

// Thread function wrapper
#ifdef _WIN32
DWORD WINAPI threadConvolve(LPVOID param) {
    ThreadData *data = (ThreadData *)param;
    // Klasik konvolüsyon: O(N*M)
    for (int i = 0; i < data->inputSize; i++) {
        for (int j = 0; j < data->kernelSize; j++) {
            data->output[i + j] += data->input[i] * data->kernel[j];
        }
    }
    return 0;
}
#else
void* threadConvolve(void *param) {
    ThreadData *data = (ThreadData *)param;
    // Klasik konvolüsyon: O(N*M)
    for (int i = 0; i < data->inputSize; i++) {
        for (int j = 0; j < data->kernelSize; j++) {
            data->output[i + j] += data->input[i] * data->kernel[j];
        }
    }
    return NULL;
}
#endif

int readWAVHeader(const char* filename, WAV_HEADER* header, long *dataOffset);
int16_t* readWAVData(const char* filename, long dataOffset, uint32_t dataSize);
void normalizeSignal(int16_t **channels, int numChannels, float **normalizedChannels, int numSamples);
void convolveAudio(float *input, int inputSize, float *kernel, int kernelSize, float *output);
void saveFilteredWAV(const char* filename, WAV_HEADER *header, float **filteredChannels, int numSamples);
int main(int argc, char *argv[]) {
    if(argc != 2) {
        fprintf(stderr, "Kullanim: %s <wav_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    long dataOffset;
    WAV_HEADER header;
    if (!readWAVHeader(argv[1], &header, &dataOffset)) {
        return EXIT_FAILURE;
    }

    int16_t *data = readWAVData(argv[1], dataOffset, header.dataSize);
    if (!data) return EXIT_FAILURE;

    int numSamples = header.dataSize / (header.numChannels * (header.bitsPerSample / 8));
    
    // 1. Kanallara Ayirma (De-interleaving)
    int16_t **channels = (int16_t **)malloc(header.numChannels * sizeof(int16_t *));
    for (int i = 0; i < header.numChannels; i++) {
        channels[i] = (int16_t *)malloc(numSamples * sizeof(int16_t));
    }
    
    for (int i = 0; i < numSamples; i++) {
        for (int ch = 0; ch < header.numChannels; ch++) {
            channels[ch][i] = data[i * header.numChannels + ch];
        }
    }

    // 2. Normalizasyon (float'a donusturme)
    float **normalizedChannels = (float **)malloc(header.numChannels * sizeof(float *));
    for (int i = 0; i < header.numChannels; i++) {
        normalizedChannels[i] = (float *)malloc(numSamples * sizeof(float));
    }
    normalizeSignal(channels, header.numChannels, normalizedChannels, numSamples);

    // 3. Konvolüsyon (Filtreleme) - MULTITHREADED
    int kernelSize = 100;
    float *low_passFilter = (float *)malloc(kernelSize * sizeof(float));
    for(int i=0; i < kernelSize; i++) {
        low_passFilter[i] = 1.0f / kernelSize; // Her eleman 0.01 olur
    }
    int outputSamples = numSamples + kernelSize - 1; // Konvolüsyon sonucu uzar!

    float **filteredChannels = (float **)malloc(header.numChannels * sizeof(float *));
    for (int i = 0; i < header.numChannels; i++) {
        filteredChannels[i] = (float *)calloc(outputSamples, sizeof(float)); // Sifirlayarak aciyoruz
    }

    // Thread data and handles
    ThreadData *threadData = (ThreadData *)malloc(header.numChannels * sizeof(ThreadData));
    
#ifdef _WIN32
    HANDLE *threads = (HANDLE *)malloc(header.numChannels * sizeof(HANDLE));
    
    // Create threads for each channel
    for (int i = 0; i < header.numChannels; i++) {
        threadData[i].input = normalizedChannels[i];
        threadData[i].inputSize = numSamples;
        threadData[i].kernel = low_passFilter;
        threadData[i].kernelSize = kernelSize;
        threadData[i].output = filteredChannels[i];
        threadData[i].channelIndex = i;
        
        threads[i] = CreateThread(NULL, 0, threadConvolve, &threadData[i], 0, NULL);
        if (threads[i] == NULL) {
            fprintf(stderr, "Thread olusturma hatasi (kanal %d)\n", i);
            return EXIT_FAILURE;
        }
    }
    
    // Wait for all threads to complete
    WaitForMultipleObjects(header.numChannels, threads, TRUE, INFINITE);
    
    // Clean up thread handles
    for (int i = 0; i < header.numChannels; i++) {
        CloseHandle(threads[i]);
    }
    free(threads);
#else
    pthread_t *threads = (pthread_t *)malloc(header.numChannels * sizeof(pthread_t));
    
    // Create threads for each channel
    for (int i = 0; i < header.numChannels; i++) {
        threadData[i].input = normalizedChannels[i];
        threadData[i].inputSize = numSamples;
        threadData[i].kernel = low_passFilter;
        threadData[i].kernelSize = kernelSize;
        threadData[i].output = filteredChannels[i];
        threadData[i].channelIndex = i;
        
        if (pthread_create(&threads[i], NULL, threadConvolve, &threadData[i]) != 0) {
            fprintf(stderr, "Thread olusturma hatasi (kanal %d)\n", i);
            return EXIT_FAILURE;
        }
    }
    
    // Wait for all threads to complete
    for (int i = 0; i < header.numChannels; i++) {
        pthread_join(threads[i], NULL);
    }
    free(threads);
#endif
    
    free(threadData);

    printf("Islem tamamlandi (multithreaded). %d ornek %d ornege yukseltildi.\n", numSamples, outputSamples);
    saveFilteredWAV("filtered_output.wav", &header, filteredChannels, outputSamples);
    // --- Bellek Temizligi ---
    free(data);
    for(int i = 0; i < header.numChannels; i++) {
        free(channels[i]);
        free(normalizedChannels[i]);
        free(filteredChannels[i]);
    }
    free(channels);
    free(normalizedChannels);
    free(filteredChannels);
    free(low_passFilter);
    

   

    return EXIT_SUCCESS;
}

void convolveAudio(float *input, int inputSize, float *kernel, int kernelSize, float *output) {
    // Klasik konvolüsyon: O(N*M)
    for (int i = 0; i < inputSize; i++) {
        for (int j = 0; j < kernelSize; j++) {
            output[i + j] += input[i] * kernel[j];
        }
    }
}

void normalizeSignal(int16_t **channels, int numChannels, float **normalizedChannels, int numSamples) {
    for (int ch = 0; ch < numChannels; ch++) {
        for (int i = 0; i < numSamples; i++) {
            normalizedChannels[ch][i] = channels[ch][i] / 32768.0f;
        }
    }
}

int16_t *readWAVData(const char *filename, long dataOffset, uint32_t dataSize) {
    FILE *file = fopen(filename, "rb");
    if (!file) return NULL;
    fseek(file, dataOffset, SEEK_SET);
    int16_t *data = (int16_t *)malloc(dataSize);
    if (data) fread(data, 1, dataSize, file);
    fclose(file);
    return data;
}

void saveFilteredWAV(const char *filename, WAV_HEADER *header, float **filteredChannels, int numSamples) {
    FILE *file = fopen(filename, "wb");
    if (!file) return;

   
    uint32_t newDataSize = numSamples * header->numChannels * (header->bitsPerSample / 8);
    header->dataSize = newDataSize;
    header->chunkSize = 36 + newDataSize; 

    fwrite(header, sizeof(WAV_HEADER), 1, file);

    
    for (int i = 0; i < numSamples; i++) {
        for (int ch = 0; ch < header->numChannels; ch++) {
            int16_t sample = (int16_t)(filteredChannels[ch][i] * 32768.0f);
            fwrite(&sample, sizeof(int16_t), 1, file);
        }
    }

    fclose(file);
}

int readWAVHeader(const char *filename, WAV_HEADER *header, long *dataOffset) {
    FILE *file = fopen(filename, "rb");
    if (!file) return 0;

    fread(header->chunkID, 4, 1, file);
    fread(&header->chunkSize, 4, 1, file);
    fread(header->format, 4, 1, file);

    if (strncmp(header->chunkID, "RIFF", 4) || strncmp(header->format, "WAVE", 4)) {
        fclose(file);
        return 0;
    }

    char id[4]; uint32_t size;
    while (fread(id, 4, 1, file) == 1) {
        fread(&size, 4, 1, file);
        if (!strncmp(id, "fmt ", 4)) {
            memcpy(header->subchunkID, id, 4);
            header->subchunkSize = size;
            fread(&header->audioFormat, 2, 1, file);
            fread(&header->numChannels, 2, 1, file);
            fread(&header->sampleRate, 4, 1, file);
            fread(&header->byteRate, 4, 1, file);
            fread(&header->bytePerBlock, 2, 1, file);
            fread(&header->bitsPerSample, 2, 1, file);
            if (size > 16) fseek(file, size - 16, SEEK_CUR);
        } else if (!strncmp(id, "data", 4)) {
            memcpy(header->dataID, id, 4);
            header->dataSize = size;
            *dataOffset = ftell(file);
            fclose(file);
            return 1;
        } else {
            fseek(file, size + (size & 1), SEEK_CUR);
        }
    }
    fclose(file);
    return 0;
}