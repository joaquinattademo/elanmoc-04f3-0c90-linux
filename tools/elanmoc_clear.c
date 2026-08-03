/*
 * elanmoc_clear.c - send the vendor remove-all command to ELAN 04f3:0c90
 *
 * Mirrors the protocol from libfprint's elanmoc driver:
 *   EP 0x01 OUT commands, EP 0x83 IN replies.
 *   remove_all = {0x40, 0xff, 0x98}, reply 2 bytes on EP 0x83.
 *   enrolled_number = {0x40, 0xff, 0x04}, reply 2 bytes on EP 0x83.
 *
 * Build: gcc -o elanmoc_clear elanmoc_clear.c $(pkg-config --cflags --libs libusb-1.0)
 * Run:   sudo ./elanmoc_clear
 */

#include <stdio.h>
#include <stdlib.h>
#include <libusb.h>

#define VID 0x04f3
#define PID 0x0c90
#define EP_OUT 0x01
#define EP_IN  0x83
#define TIMEOUT 5000

static int send_cmd(libusb_device_handle *h, const unsigned char *cmd,
                    size_t cmd_len, int resp_len)
{
  int r;
  unsigned char buf[256] = {0};
  int transferred = 0;

  r = libusb_bulk_transfer(h, EP_OUT, (unsigned char *)cmd, cmd_len,
                           &transferred, TIMEOUT);
  if (r < 0) {
    fprintf(stderr, "bulk OUT failed: %s\n", libusb_error_name(r));
    return r;
  }

  if (resp_len > 0) {
    r = libusb_bulk_transfer(h, EP_IN, buf, resp_len, &transferred, TIMEOUT);
    if (r < 0) {
      fprintf(stderr, "bulk IN failed: %s\n", libusb_error_name(r));
      return r;
    }
    printf("reply (%d bytes):", transferred);
    for (int i = 0; i < transferred; i++)
      printf(" %02x", buf[i]);
    printf("\n");
  }
  return 0;
}

int main(void)
{
  libusb_device_handle *h = NULL;
  int r;

  r = libusb_init(NULL);
  if (r < 0) { fprintf(stderr, "libusb_init failed\n"); return 1; }

  h = libusb_open_device_with_vid_pid(NULL, VID, PID);
  if (!h) { fprintf(stderr, "device 04f3:0c90 not found\n"); return 1; }

  if (libusb_kernel_driver_active(h, 0))
    libusb_detach_kernel_driver(h, 0);

  r = libusb_reset_device(h);
  if (r < 0) fprintf(stderr, "reset: %s\n", libusb_error_name(r));
  else printf("reset ok\n");

  r = libusb_claim_interface(h, 0);
  if (r < 0) { fprintf(stderr, "claim failed: %s\n", libusb_error_name(r)); return 1; }

  /* set mode (same as driver: 40 ff 14 00) */
  unsigned char setmode[] = {0x40, 0xff, 0x14, 0x00};
  send_cmd(h, setmode, sizeof(setmode), 2);

  /* enrolled number before */
  printf("enrolled before: ");
  unsigned char en[] = {0x40, 0xff, 0x04};
  send_cmd(h, en, sizeof(en), 2);

  /* remove all */
  printf("sending remove_all (40 ff 98)...\n");
  unsigned char rm[] = {0x40, 0xff, 0x98};
  r = send_cmd(h, rm, sizeof(rm), 2);
  if (r < 0) {
    fprintf(stderr, "remove_all failed - sensor may not support it\n");
  }

  /* enrolled number after */
  printf("enrolled after: ");
  send_cmd(h, en, sizeof(en), 2);

  libusb_release_interface(h, 0);
  libusb_close(h);
  libusb_exit(NULL);
  return 0;
}
