/*
 * elanmoc_count.c - read-only enrolled count on ELAN 04f3:0c90
 * Run: sudo systemctl stop fprintd; sudo ./elanmoc_count
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <libusb.h>

#define VID 0x04f3
#define PID 0x0c90
#define EP_OUT 0x01
#define EP_IN  0x83
#define TIMEOUT 5000

static int raw_send(libusb_device_handle *h, const unsigned char *cmd,
                    size_t cmd_len, unsigned char *buf, size_t buf_len)
{
  int transferred = 0;
  int r = libusb_bulk_transfer(h, EP_OUT, (unsigned char *)cmd, cmd_len,
                               &transferred, TIMEOUT);
  if (r < 0) return r;
  r = libusb_bulk_transfer(h, EP_IN, buf, buf_len, &transferred, TIMEOUT);
  if (r < 0) return r;
  return transferred;
}

int main(void)
{
  libusb_device_handle *h = NULL;
  unsigned char reply[64];
  int n, i;

  libusb_init(NULL);
  h = libusb_open_device_with_vid_pid(NULL, VID, PID);
  if (!h) { fprintf(stderr, "device not found\n"); return 1; }
  if (libusb_kernel_driver_active(h, 0))
    libusb_detach_kernel_driver(h, 0);
  libusb_reset_device(h);
  usleep(200000);
  libusb_claim_interface(h, 0);

  for (i = 0; i < 500; i++)
    {
      unsigned char cmd[] = {0x40, 0xff, 0x00};
      memset(reply, 0, sizeof(reply));
      n = raw_send(h, cmd, sizeof(cmd), reply, 16);
      if (n >= 2 && reply[1] == 0x03) break;
      usleep(5000);
    }

  unsigned char en[] = {0x40, 0xff, 0x04};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, en, sizeof(en), reply, 16);
  printf("enrolled count: ");
  for (int k = 0; k < n && k < 8; k++) printf("%02x ", reply[k]);
  printf("(hex; byte1 = number of templates, 9 max)\n");

  libusb_release_interface(h, 0);
  libusb_close(h);
  libusb_exit(NULL);
  return 0;
}
