SRC = sound_seg.c
OBJ = sound_seg.o

CFLAGS = -DDEBUG -fsanitize=address -W -Wall -pedantic -ansi


$(OBJ): $(SRC)
		gcc -c $(SRC) $(CFLAGS) -o $(OBJ)

clean: 
		rm -f $(OBJ) 
