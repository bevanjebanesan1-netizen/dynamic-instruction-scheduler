CC     = g++
OPT    = -O3
WARN   = -Wall
CFLAGS = $(OPT) $(WARN)

SIM_SRC = sim_proc.cc
SIM_OBJ = sim_proc.o

all: sim
	@echo "my work is done here..."

sim: $(SIM_OBJ)
	$(CC) -o sim $(CFLAGS) $(SIM_OBJ)
	@echo "-----------DONE WITH sim-----------"

.cc.o:
	$(CC) $(CFLAGS) -c $*.cc

clean:
	rm -f *.o sim

clobber:
	rm -f *.o
