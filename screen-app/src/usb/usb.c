
#include "./usb.h"
#include <libudev.h>

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>

#define MOUNT_USB_PATH "/home/prz/printer_data/gcodes/USB"
#define MOUNT_CMD_VFAT "mount -t vfat -o codepage=437,iocharset=ascii"

// static char usb_dev[1024];
usb_gcode usb_data;

void mount_usb_dev(const char * dev,const char *dev_type){

    char cmd[1024] = {0};
    if(dev_type == NULL)
        return;
    pthread_mutex_lock(&usb_data.mutex); 
    if(!strcmp(dev_type,"vfat"))
        snprintf(cmd,1024,"%s %s %s",MOUNT_CMD_VFAT,dev,MOUNT_USB_PATH);
    else 
        snprintf(cmd,1024,"mount %s %s",dev,MOUNT_USB_PATH);
    printf("cmd : %s\n",cmd);
    if(!system(cmd)){
        printf("挂载成功！\n");
        usb_data.state = USB_TRUE;
        //usb_data.gcode_files_num = get_gcode_files(MOUNT_USB_PATH, usb_data.gcode_files);
    }else{
        printf("挂载失败!\n");
    }
    pthread_mutex_unlock(&usb_data.mutex);
}

void remove_usb_dev(){

    char cmd[1024] = {0};
    snprintf(cmd,1024,"umount  %s",MOUNT_USB_PATH);
    pthread_mutex_lock(&usb_data.mutex); 
    usb_data.state = USB_FLASE;
    pthread_mutex_unlock(&usb_data.mutex);
    while (1){
        pthread_mutex_lock(&usb_data.mutex); 
        enum usb_mount code = usb_data.mount;
        pthread_mutex_unlock(&usb_data.mutex);
        if(code == USB_MOUNT_IDLE)
            break;
    }
    if(!system(cmd)){    
       printf("卸载U盘\n");
    }
}

void set_usb_type(enum usb_mount code){
    pthread_mutex_lock(&usb_data.mutex); 
    usb_data.mount = code;
    pthread_mutex_unlock(&usb_data.mutex);
}

int get_usb_state(){
    pthread_mutex_lock(&usb_data.mutex); 
    int state = usb_data.state;
    pthread_mutex_unlock(&usb_data.mutex);
    return state;
}

// 打印设备及其子设备（分区）信息
void print_device_info(struct udev_device *dev, const char *event_type) {
    //const char *devnode = udev_device_get_devnode(dev); // 主设备节点（如 /dev/sda）
    const char *devtype = udev_device_get_devtype(dev);
    const char *id_bus = udev_device_get_property_value(dev, "ID_BUS");
    //const char *id_model = udev_device_get_property_value(dev, "ID_MODEL");
 
    if(!strcmp("remove",event_type))
        remove_usb_dev();
    // 如果是 USB 磁盘设备，尝试获取分区信息
    if (id_bus && strcmp(id_bus, "usb") == 0 && devtype && strcmp(devtype, "disk") == 0) {
        struct udev *udev = udev_device_get_udev(dev);
        struct udev_enumerate *enumerate = udev_enumerate_new(udev);
 
        // 枚举所有子设备（分区）
        udev_enumerate_add_match_parent(enumerate, dev);
        udev_enumerate_scan_devices(enumerate);
        struct udev_list_entry *devices = udev_enumerate_get_list_entry(enumerate);
        struct udev_list_entry *entry;
 
        printf("\n=== 分区信息 ===\n");
        udev_list_entry_foreach(entry, devices) {
            const char *path = udev_list_entry_get_name(entry);
            struct udev_device *child = udev_device_new_from_syspath(udev, path);
            if (child) {
                usleep(200000);
                const char *child_devnode = udev_device_get_devnode(child); // 分区节点（如 /dev/sda1）
                const char *child_fstype = udev_device_get_property_value(child, "ID_FS_TYPE");
                const char *child_label = udev_device_get_property_value(child, "ID_FS_LABEL");
 
                printf("分区: %s\n", child_devnode ? child_devnode : "N/A");
                printf("  文件系统: %s\n", child_fstype ? child_fstype : "N/A");
                printf("  卷标: %s\n", child_label ? child_label : "N/A");
                mount_usb_dev(child_devnode,child_fstype);
                udev_device_unref(child);
                
            }
        }
        udev_enumerate_unref(enumerate);
    }
}
 
// 扫描当前已连接的 USB 设备
void scan_existing_usb_devices(struct udev *udev) {
    struct udev_enumerate *enumerate = udev_enumerate_new(udev);
    struct udev_list_entry *devices, *entry;
 
    // 匹配 block 子系统的 disk 设备
    udev_enumerate_add_match_subsystem(enumerate, "block");
    udev_enumerate_add_match_property(enumerate, "DEVTYPE", "disk");
    udev_enumerate_scan_devices(enumerate);
 
    devices = udev_enumerate_get_list_entry(enumerate);
    udev_list_entry_foreach(entry, devices) {
        const char *path = udev_list_entry_get_name(entry);
        struct udev_device *dev = udev_device_new_from_syspath(udev, path);
        if (dev) {
            const char *id_bus = udev_device_get_property_value(dev, "ID_BUS");
            if (id_bus && strcmp(id_bus, "usb") == 0) {
                print_device_info(dev, "已连接"); // 标记为“已连接”事件
            }
            udev_device_unref(dev);
        }
    }
    udev_enumerate_unref(enumerate);
}
 
// 线程函数：监听 U 盘热插拔
void *usb_mount_pthread(void *arg) {
    (void)arg;
    struct udev *udev;
    struct udev_monitor *mon;
    int fd;
 
    remove_usb_dev();
    udev = udev_new();
    if (!udev) {
        fprintf(stderr, "Failed to initialize udev\n");
        return NULL;
    }
 
    // 初始化时扫描已连接的 USB 设备
    scan_existing_usb_devices(udev);
 
    mon = udev_monitor_new_from_netlink(udev, "udev");
    if (!mon) {
        fprintf(stderr, "Failed to create udev monitor\n");
        udev_unref(udev);
        return NULL;
    }
 
    udev_monitor_filter_add_match_subsystem_devtype(mon, "block", "disk");
    udev_monitor_enable_receiving(mon);
    fd = udev_monitor_get_fd(mon);
 
    printf("等待 U 盘热插拔事件...\n");
 
    while (1) {
        fd_set fds;
        struct timeval tv;
        int ret;
 
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        tv.tv_sec = 0;
        tv.tv_usec = 0;
 
        ret = select(fd + 1, &fds, NULL, NULL, &tv);
        if (ret > 0 && FD_ISSET(fd, &fds)) {
            struct udev_device *dev = udev_monitor_receive_device(mon);
            if (dev) {
                const char *action = udev_device_get_action(dev);
                if (action && (strcmp(action, "add") == 0 || strcmp(action, "remove") == 0)) {
                    print_device_info(dev, action); // 标记为“插入”或“拔出”事件
                }
                udev_device_unref(dev);
            }
        }
        usleep(250 * 1000);
    }
    udev_monitor_unref(mon);
    udev_unref(udev);
    return NULL;
}
 
// 初始化 USB 监听线程
int usb_mount_init() {
    pthread_t usb_thread;
    pthread_mutex_init(&usb_data.mutex, NULL);
    if (pthread_create(&usb_thread, NULL, usb_mount_pthread, NULL) != 0) {
        perror("usb_mount_init failed");
        return 1;
    }
    pthread_detach(usb_thread);
    return 0;
}