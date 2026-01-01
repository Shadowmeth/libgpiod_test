all:
		arm-linux-gcc main.c -o main \
		-I/home/syedkhs/Projects/thirdparty/staging/usr/include/ \
		-L/home/syedkhs/Projects/thirdparty/staging/usr/lib/ -lgpiod \
		&& cp main /home/syedkhs/Projects/embedded-linux-bbb-labs/integration/nfsroot/usr/bin
