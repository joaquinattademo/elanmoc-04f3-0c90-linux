/*
 * elanmoc_delete.c - delete a template by user id on ELAN 04f3:0c90
 *
 * Mirrors the driver's elanmoc_delete_print / elan_delete_run_state:
 *   cmd = {0x40,0xff,0x13} + userdata(95B) padded to 128B
 *   userdata = [0,0,len,userid...]
 *   reply 2 bytes on EP 0x83; success when byte1 == 0x00
 *
 * Build: gcc -o elanmoc_delete elanmoc_delete.c $(pkg-config --cflags --libs libusb-1.0)
 * Run:   sudo systemctl stop fprintd; sudo ./elanmoc_delete "USERID"
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libusb.h>

#define VID 0x04f3
#define PID 0x0c90
#define EP_OUT 0x01
#define EP_IN  0x83
#define TIMEOUT 5000
#define CAL_RETRY 500
#define USERDATA_SIZE 95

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

static void dump(const unsigned char *b, int n)
{
  for (int i = 0; i < n; i++)
    printf("%02x ", b[i]);
  printf("\n");
}

static int wait_ready(libusb_device_handle *h)
{
  unsigned char reply[16];
  for (int i = 0; i < CAL_RETRY; i++)
    {
      unsigned char cmd[] = {0x40, 0xff, 0x00};
      int n = raw_send(h, cmd, sizeof(cmd), reply, 16);
      if (n >= 2 && reply[1] == 0x03) return 1;
      usleep(5000);
    }
  return 0;
}

int main(int argc, char **argv)
{
  if (argc < 2)
    {
      fprintf(stderr, "usage: %s USERID\n", argv[0]);
      return 1;
    }
  const char *userid = argv[1];
  size_t len = strlen(userid);

  libusb_device_handle *h = NULL;
  unsigned char reply[64];
  int n;

  libusb_init(NULL);
  h = libusb_open_device_with_vid_pid(NULL, VID, PID);
  if (!h) { fprintf(stderr, "device not found\n"); return 1; }
  if (libusb_kernel_driver_active(h, 0))
    libusb_detach_kernel_driver(h, 0);

  libusb_reset_device(h);
  usleep(200000);
  libusb_claim_interface(h, 0);

  if (!wait_ready(h)) { fprintf(stderr, "sensor not ready\n"); return 1; }

  /* set mode */
  unsigned char setmode[] = {0x40, 0xff, 0x14, 0x00};
  n = raw_send(h, setmode, sizeof(setmode), reply, 16);
  printf("setmode: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* enrolled before */
  unsigned char en[] = {0x40, 0xff, 0x04};
  n = raw_send(h, en, sizeof(en), reply, 16);
  printf("enrolled before: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* build delete command exactly like the driver:
   *   compose_cmd allocates 128 bytes, copies 3 header bytes
   *   then memcpy(cmd_buf+3, data, 95) where data = userid_buf
   *   and userid_buf = [0, 0, len, userid...] (ELAN_USERDATE_SIZE=95)
   */
  unsigned char cmd[128];
  memset(cmd, 0, sizeof(cmd));
  cmd[0] = 0x40; cmd[1] = 0xff; cmd[2] = 0x13;
  cmd[3] = 0x00; cmd[4] = 0x00; cmd[5] = (unsigned char)len;
  memcpy(cmd + 6, userid, len);  /* == memcpy(cmd+3, userdata, 95) with userdata[0..2]=0,0,len */

  printf("deleting user id \"%s\" (len %zu)\n", userid, len);
  n = raw_send(h, cmd, sizeof(cmd), reply, 16);
  printf("delete reply: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* enrolled after */
  n = raw_send(h, en, sizeof(en), reply, 16);
  printf("enrolled after: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  libusb_release_interface(h, 0);
  libusb_close(h);
  libusb_exit(NULL);
  return 0;
}
