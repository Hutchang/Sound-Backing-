SRC = sound_seg.c
OBJ = sound_seg.o

CFLAGS = -DDEBUG -fsanitize=address -W -Wall -pedantic -ansi


sound_seg: $(SRC)
		gcc -c $(SRC) $(CFLAGS) -o $(OBJ)

clean: 
		rm sound_seg 

run:	
		./sound_seg
