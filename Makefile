all: fib helloworld shell
	./shell

fib: fib.c
	gcc fib.c -o fib

helloworld: helloworld.c
	gcc helloworld.c -o helloworld

shell: simple-shell.c
	gcc simple-shell.c -o shell

clean:
	rm -f fib helloworld shell
