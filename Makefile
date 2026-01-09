all: compile run

compile:
	gcc -Wall -O2 wav_write.c -o wav_write -lm

run:
	./wav_write

clean:
	rm wav_write output.wav
