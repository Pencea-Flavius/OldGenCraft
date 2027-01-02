TARGET = mcpsp-menu
include sources.mk
OBJS = $(patsubst %.cpp,%.o,$(patsubst %.c,%.o,$(patsubst %.S,%.o,$(GAME_SRCS))))

INCDIR = src
EXTRA_CFLAGS ?=

CFLAGS = -O2 -G0 -Wall -MMD -MP $(EXTRA_CFLAGS)
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LDFLAGS = -Wl,--wrap=_sbrk   # main_psp.cpp: how much the heap leaves
LIBS = -lpspgum -lpspgu -lpspge -lpspfpu -lpspdisplay -lpspctrl -lpsppower -lpspaudio -lpspmp3 -lpsputility -lpspnet_apctl -lpspnet_adhoc -lpspnet_adhocctl -lpspnet_inet -lpspnet -lpspwlan -lpng -lz -lm -lstdc++

EXTRA_TARGETS = EBOOT.PBP

PSP_EBOOT_TITLE = Minecraft PlayStation Portable Edition

PRESENT = presentation
PSP_EBOOT_ICON  = $(if $(wildcard $(PRESENT)/ICON0.PNG),$(PRESENT)/ICON0.PNG,NULL)
PSP_EBOOT_ICON1 = $(if $(wildcard $(PRESENT)/ICON1.PMF),$(PRESENT)/ICON1.PMF,NULL)
PSP_EBOOT_PIC0  = $(if $(wildcard $(PRESENT)/PIC0.PNG),$(PRESENT)/PIC0.PNG,NULL)
PSP_EBOOT_PIC1  = $(if $(wildcard $(PRESENT)/PIC1.PNG),$(PRESENT)/PIC1.PNG,NULL)
PSP_EBOOT_SND0  = $(if $(wildcard $(PRESENT)/SND0.AT3),$(PRESENT)/SND0.AT3,NULL)

PSP_LARGE_MEMORY = 1

BUILD_PRX = 1

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

-include $(OBJS:.o=.d)

EBOOT_ASSETS := $(filter-out NULL,$(PSP_EBOOT_ICON) $(PSP_EBOOT_ICON1) \
                                  $(PSP_EBOOT_PIC0) $(PSP_EBOOT_PIC1) \
                                  $(PSP_EBOOT_SND0))
EBOOT.PBP: $(EBOOT_ASSETS)

clean: clean-deps
clean-deps:
	@rm -f $(OBJS:.o=.d)

dist: EBOOT.PBP
	@packaging/package.sh dev psp
