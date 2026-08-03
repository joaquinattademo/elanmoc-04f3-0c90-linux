/*
 * elanmoc_wipe.c - mirror the driver's dev_init exactly, then remove all
 *                  templates on ELAN 04f3:0c90.
 *
 * dev_init: cal status 40 ff 00 retried until buffer_in[1] == 0x03,
 *           set mode 40 ff 14 00, fw 40 19, dim 00 0c, enrolled 40 ff 04.
 * Then: remove_all 40 ff 98, and enrolled again to confirm.
 *
 * Build: gcc -o elanmoc_wipe elanmoc_wipe.c $(pkg-config --cflags --libs libusb-1.0)
 * Run:   sudo systemctl stop fprintd; sudo ./elanmoc_wipe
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

int main(void)
{
  libusb_device_handle *h = NULL;
  unsigned char reply[256];
  int n, i;
  int ok = 0;

  libusb_init(NULL);
  h = libusb_open_device_with_vid_pid(NULL, VID, PID);
  if (!h) { fprintf(stderr, "device not found\n"); return 1; }

  if (libusb_kernel_driver_active(h, 0))
    libusb_detach_kernel_driver(h, 0);

  libusb_reset_device(h);
  usleep(200000);
  libusb_claim_interface(h, 0);

  /* DEV_WAIT_READY: cal status until byte1 == 0x03 (driver retries 500x) */
  for (i = 0; i < CAL_RETRY; i++)
    {
      unsigned char cmd[] = {0x40, 0xff, 0x00};
      memset(reply, 0, sizeof(reply));
      n = raw_send(h, cmd, sizeof(cmd), reply, 16);
      if (n >= 2 && reply[1] == 0x03) { ok = 1; break; }
      usleep(5000);
    }
  printf("cal: %s (retries=%d, reply: ", ok ? "READY" : "FAILED", i);
  dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));
  if (!ok) { fprintf(stderr, "sensor not ready, aborting\n"); return 1; }

  /* DEV_SET_MODE: 40 ff 14 00 */
  unsigned char setmode[] = {0x40, 0xff, 0x14, 0x00};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, setmode, sizeof(setmode), reply, 16);
  printf("setmode: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* DEV_GET_VER: 40 19 */
  unsigned char fw[] = {0x40, 0x19};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, fw, sizeof(fw), reply, 16);
  printf("fwver: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* DEV_GET_DIM: 00 0c */
  unsigned char dim[] = {0x00, 0x0c};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, dim, sizeof(dim), reply, 16);
  printf("dim: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* DEV_GET_ENROLLED: 40 ff 04 */
  unsigned char en[] = {0x40, 0xff, 0x04};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, en, sizeof(en), reply, 16);
  printf("enrolled before: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* remove_all: 40 ff 98 */
  printf("== sending remove_all (40 ff 98) ==\n");
  unsigned char rm[] = {0x40, 0xff, 0x98};
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, rm, sizeof(rm), reply, 16);
  printf("remove_all reply: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  /* enrolled after */
  memset(reply, 0, sizeof(reply));
  n = raw_send(h, en, sizeof(en), reply, 16);
  printf("enrolled after: %d bytes: ", n); dump(reply, n < 0 ? 0 : (n < 8 ? n : 8));

  libusb_release_interface(h, 0);
  libusb_close(h);
  libusb_exit(NULL);
  return 0;
}
