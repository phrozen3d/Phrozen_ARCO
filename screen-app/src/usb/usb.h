#ifndef LIBUSB_H_
#define LIBUSB_H_


#include <pthread.h>

#define USB_TRUE 1
#define USB_FLASE 0

enum usb_mount{
    USB_MOUNT_IDLE = 0,
    USB_MOUNT_COPY,
};

typedef struct 
{
    int state;
    enum usb_mount mount;
    pthread_mutex_t mutex;
}usb_gcode;

extern int usb_mount_init();
extern usb_gcode usb_data;
extern int get_usb_state();
extern void set_usb_type(enum usb_mount code);

#endif