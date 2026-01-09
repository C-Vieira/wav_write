/*
 * ----------------------------   WAV_WRITE ------------------------------------
 * Terminal program for writing basic square wave notes to a wav file
 * Based on:
 * https://stackoverflow.com/questions/23030980/creating-a-stereo-wav-file-using-c
 */

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Standard header for a wav file
typedef struct {
  char chunk_id[4];   // 4 Bytes
  int32_t chunk_size; // 4 Bytes
  char format[4];     // 4 Bytes

  char subchunk_id[4];     // 4 Bytes
  int32_t subchunk1_size;  // 4 Bytes
  int16_t audio_format;    // 2 Bytes
  int16_t num_channels;    // 2 Bytes
  int32_t sample_rate;     // 4 Bytes
  int32_t byte_rate;       // 4 Bytes
  int16_t block_align;     // 2 Bytes
  int16_t bits_per_sample; // 2 Bytes

  char subchunk2_id[4];   // 4 Bytes
  int32_t subchunk2_size; // 4 Bytes
} wavfile_header_t;

// Standard values for CD-quality audio
#define SUBCHUNK1_SIZE (16)
#define AUDIO_FORMAT (1) // For PCM
#define NUM_CHANNELS (2)
#define SAMPLE_RATE (44100)

#define BITS_PER_SAMPLE (16)

#define BYTE_RATE (SAMPLE_RATE * NUM_CHANNELS * BITS_PER_SAMPLE / 8)
#define BLOCK_ALIGN (NUM_CHANNELS * BITS_PER_SAMPLE / 8)

// Returns 0 on success and -1 on failure
int write_pcm16_stereo_header(FILE *file_p, int32_t sample_rate,
                              int32_t frame_count) {
  int ret;

  wavfile_header_t wav_header;
  int32_t subchunk2_size;
  int32_t chunk_size;

  size_t write_count;

  subchunk2_size = frame_count * NUM_CHANNELS * BITS_PER_SAMPLE / 8;
  chunk_size = 4 + (8 + SUBCHUNK1_SIZE) + (8 + subchunk2_size);

  wav_header.chunk_id[0] = 'R';
  wav_header.chunk_id[1] = 'I';
  wav_header.chunk_id[2] = 'F';
  wav_header.chunk_id[3] = 'F';

  wav_header.chunk_size = chunk_size;

  wav_header.format[0] = 'W';
  wav_header.format[1] = 'A';
  wav_header.format[2] = 'V';
  wav_header.format[3] = 'E';

  wav_header.subchunk_id[0] = 'f';
  wav_header.subchunk_id[1] = 'm';
  wav_header.subchunk_id[2] = 't';
  wav_header.subchunk_id[3] = ' ';

  wav_header.subchunk1_size = SUBCHUNK1_SIZE;
  wav_header.audio_format = AUDIO_FORMAT;
  wav_header.num_channels = NUM_CHANNELS;
  wav_header.sample_rate = sample_rate;
  wav_header.byte_rate = BYTE_RATE;
  wav_header.block_align = BLOCK_ALIGN;
  wav_header.bits_per_sample = BITS_PER_SAMPLE;

  wav_header.subchunk2_id[0] = 'd';
  wav_header.subchunk2_id[1] = 'a';
  wav_header.subchunk2_id[2] = 't';
  wav_header.subchunk2_id[3] = 'a';
  wav_header.subchunk2_size = subchunk2_size;

  write_count = fwrite(&wav_header, sizeof(wavfile_header_t), 1, file_p);

  ret = (1 != write_count) ? -1 : 0;

  return ret;
}

// Data structure representing a single frame with two channels
typedef struct {
  int16_t left;
  int16_t right;
} pcm16_stereo_t;

pcm16_stereo_t *allocate_pcm16_stereo_buffer(int32_t frame_count) {
  return (pcm16_stereo_t *)malloc(sizeof(pcm16_stereo_t) * frame_count);
}

// Returns the number of audio frames successfully written
size_t write_pcm16_wav_data(FILE *file_p, int32_t frame_count,
                            pcm16_stereo_t *buffer_p) {
  size_t ret;

  ret = fwrite(buffer_p, sizeof(pcm16_stereo_t), frame_count, file_p);

  return ret;
}

// Generates two sawtooth waves at two frequencies and amplitudes
int generate_dual_sawtooth(double frequency1, double amplitude1,
                           double frequency2, double amplitude2,
                           int32_t sample_rate, int32_t frame_count,
                           pcm16_stereo_t *buffer_p) {
  int ret = 0;
  double sample_rate_d = (double)sample_rate;
  double sample_period = 1.0 / sample_rate_d;

  double period1, period2;
  double phase1, phase2;
  double slope1, slope2;

  int32_t k;

  // Check for the violation of the Nyquist limit (???)
  if ((frequency1 * 2 >= sample_rate_d) || (frequency2 * 2 >= sample_rate_d)) {
    ret = -1;
    goto error0;
  }

  // Compute the period
  period1 = 1.0 / frequency1;
  period2 = 1.0 / frequency2;

  // Compute the slope
  slope1 = amplitude1 / period1;
  slope2 = amplitude2 / period2;

  for (k = 0, phase1 = 0.0, phase2 = 0.0; k < frame_count; k++) {
    phase1 += sample_period;
    phase1 = (phase1 > period1) ? (phase1 - period1) : phase1;

    phase2 += sample_period;
    phase2 = (phase2 > period2) ? (phase2 - period2) : phase2;

    buffer_p[k].left = (int16_t)(phase1 * slope1);
    buffer_p[k].right = (int16_t)(phase2 * slope2);
  }

error0:
  return ret;
}

// Generates a sine wave from a frequency and amplitude values
int generate_sine_wave(double frequency, double amplitude, int32_t sample_rate,
                       int32_t frame_count, pcm16_stereo_t *buffer_p) {
  int ret = 0;

  double sample_rate_d = (double)sample_rate;

  double phase_increment = (2.0 * 3.141592653589) / sample_rate_d;
  double current_phase = 0.0;

  for (int i = 0; i < frame_count; i++) {
    buffer_p[i].left = amplitude * sin(frequency * current_phase);
    buffer_p[i].right = amplitude * sin(frequency * current_phase);

    current_phase += phase_increment;
  }

  return ret;
}

int g_offset = 0;

// Generates a square wave from a frequency and amplitude values
int generate_square_wave(double frequency, double amplitude,
                         int32_t sample_rate, int32_t frame_count,
                         pcm16_stereo_t *buffer_p) {
  int ret = 0;

  double sample_rate_d = (double)sample_rate;
  double t = 0.0;

  for (int i = 0; i < frame_count; i++) {
    int phase = sin(t * frequency * 2.0 * 3.141592653589) >= 0.0 ? 1.0 : -1.0;

    buffer_p[i + g_offset].left = amplitude * phase;
    buffer_p[i + g_offset].right = amplitude * phase;

    t += (1.0 / sample_rate_d);
  }
  g_offset += frame_count;

  return ret;
}

#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))

typedef enum { A4, B4, C4, D4, E4, F4, G4, NUM_NOTES } notes_e;

// Struct representing a note
typedef struct {
  double frequency;
  double duration;
} note_t;

const double g_note_table[NUM_NOTES] = {
    [A4] = 440.0, [B4] = 493.9, [C4] = 261.6, [D4] = 293.6,
    [E4] = 329.6, [F4] = 349.2, [G4] = 392.0,
};

int main(void) {
  int ret;
  FILE *file_p;

  double frequency1 = 493.9; // B4
  double amplitude1 = 0.65 * (double)SHRT_MAX;
  double frequency2 = 392.0; // G4
  double amplitude2 = 0.75 * (double)SHRT_MAX;

  // Get user input
  note_t notes[256];

  char input[256];

  printf("\n\t------ TERM TO WAVE ------\n\n");
  printf("  Notes: a b c d e f g | s for silent note\n\n");
  printf("  Default note duration: 0.5 s\n  Enter 1 for 1 second note\n\n");
  printf("  Enter notes and durations: ");

  scanf("\n%[^\n]%*c", input);

  // Convert input string into notes
  int note_count = 0;
  char next = 0;
  for (int i = 0; i < strlen(input); i++) {
    if (i < strlen(input))
      next = input[i + 1];
    switch (input[i]) {
    case 'a':
    case 'A':
      notes[note_count] = (note_t){g_note_table[A4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'b':
    case 'B':
      notes[note_count] = (note_t){g_note_table[B4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'c':
    case 'C':
      notes[note_count] = (note_t){g_note_table[C4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'd':
    case 'D':
      notes[note_count] = (note_t){g_note_table[D4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'e':
    case 'E':
      notes[note_count] = (note_t){g_note_table[E4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'f':
    case 'F':
      notes[note_count] = (note_t){g_note_table[F4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 'g':
    case 'G':
      notes[note_count] = (note_t){g_note_table[G4], (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    case 's':
    case 'S':
      notes[note_count] = (note_t){0.0, (next == 49) ? 1.0 : 0.5};
      note_count++;
      break;
    }
  }

  double duration = 0.0; // In seconds
  for (int i = 0; i < note_count; i++) {
    duration += notes[i].duration;
  }
  // printf("duration is: %f\n", duration);

  int32_t frame_count = duration * SAMPLE_RATE;

  pcm16_stereo_t *buffer_p = NULL;

  size_t written;

  // Open the wav file
  file_p = fopen("./output.wav", "wb");
  if (file_p == NULL) {
    perror("fopen failed in main");
    ret = -1;
    goto error0;
  }

  // Allocate data buffer
  buffer_p = allocate_pcm16_stereo_buffer(frame_count);
  if (buffer_p == NULL) {
    perror("buffer allocation failed in main");
    ret = -1;
    goto error1;
  }

  // Fill the buffer
  for (int i = 0; i < ARRAY_SIZE(notes); i++) {
    ret = generate_square_wave(notes[i].frequency, amplitude2, SAMPLE_RATE,
                               notes[i].duration * SAMPLE_RATE, buffer_p);
  }

  if (ret < 0) {
    fprintf(stderr, "generate_dual_sawtooth failed in main");
    ret = -1;
    goto error2;
  }

  // Write the wav file header
  ret = write_pcm16_stereo_header(file_p, SAMPLE_RATE, frame_count);
  if (ret < 0) {
    perror("write_pcm16_stereo_header failed in main");
    ret = -1;
    goto error2;
  }

  // Write the data out to a file
  written = write_pcm16_wav_data(file_p, frame_count, buffer_p);
  if (written < frame_count) {
    perror("write_pcm16_wav_data failed in main");
    ret = -1;
    goto error2;
  }

  // Free and close file handles
error2:
  free(buffer_p);
error1:
  fclose(file_p);
error0:
  return ret;
}
