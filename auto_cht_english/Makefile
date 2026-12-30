EE_BIN = auto_cht.elf
EE_OBJS = main.o ui_pad.o iso_reader.o \
          sio2man_irx.o padman_irx.o mcman_irx.o iomanX_irx.o fileXio_irx.o \
          bdm_irx.o bdmfs_fatfs_irx.o usbd_irx.o usbmass_bd_irx.o
EE_INCS = -I$(PS2SDK)/ports/include
EE_LDFLAGS = -L$(PS2SDK)/ports/lib
EE_LIBS = -lz -ldebug -lpatches -lfileXio -lpad -lelf-loader

all: $(EE_BIN)

sio2man_irx.c:
	bin2c $(PS2SDK)/iop/irx/sio2man.irx sio2man_irx.c sio2man_irx

padman_irx.c:
	bin2c $(PS2SDK)/iop/irx/padman.irx padman_irx.c padman_irx

mcman_irx.c:
	bin2c $(PS2SDK)/iop/irx/mcman.irx mcman_irx.c mcman_irx

iomanX_irx.c:
	bin2c $(PS2SDK)/iop/irx/iomanX.irx iomanX_irx.c iomanX_irx

fileXio_irx.c:
	bin2c $(PS2SDK)/iop/irx/fileXio.irx fileXio_irx.c fileXio_irx

bdm_irx.c:
	bin2c $(PS2SDK)/iop/irx/bdm.irx bdm_irx.c bdm_irx

bdmfs_fatfs_irx.c:
	bin2c $(PS2SDK)/iop/irx/bdmfs_fatfs.irx bdmfs_fatfs_irx.c bdmfs_fatfs_irx

usbd_irx.c:
	bin2c $(PS2SDK)/iop/irx/usbd.irx usbd_irx.c usbd_irx

usbmass_bd_irx.c:
	bin2c $(PS2SDK)/iop/irx/usbmass_bd.irx usbmass_bd_irx.c usbmass_bd_irx

clean:
	rm -f $(EE_BIN) $(EE_OBJS) sio2man_irx.c padman_irx.c mcman_irx.c iomanX_irx.c fileXio_irx.c bdm_irx.c bdmfs_fatfs_irx.c usbd_irx.c usbmass_bd_irx.c

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
