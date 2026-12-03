#include <config.h>
#include <string.h>
#include <libusb.h>
#include "internal.h"

/*
 * In-process stand-ins for the libusb calls that open devices and move data.
 * Defined in the test program, they take precedence over the shared libusb
 * for every caller linked into it, so the drivers under test talk only to
 * these. Nothing here forwards to the real library.
 */

struct fake_dev {
	uint8_t bus, addr, port;
	uint16_t vid, pid;
};

struct in_item {
	int err;
	GByteArray *data;
	size_t off;
	gboolean timed_out;
};

int usbfake_open_result;
int usbfake_claim_result;
int usbfake_control_out_result;
int usbfake_bulk_out_result;
gboolean usbfake_short_write;
unsigned usbfake_open_count;
unsigned usbfake_close_count;
unsigned usbfake_release_count;
unsigned usbfake_bulk_in_calls;
unsigned usbfake_bulk_in_gate;

static GPtrArray *devices;
static GPtrArray *outs;
static GQueue bulk_in = G_QUEUE_INIT;
static GQueue control_in = G_QUEUE_INIT;
static int seq;
static int fake_handle;

static void xfer_free(gpointer p)
{
	struct usbfake_xfer *x = p;

	g_byte_array_unref(x->data);
	g_free(x);
}

static void item_free(gpointer p)
{
	struct in_item *it = p;

	if (it->data)
		g_byte_array_unref(it->data);
	g_free(it);
}

void usbfake_reset(void)
{
	if (devices)
		g_ptr_array_unref(devices);
	devices = g_ptr_array_new_with_free_func(g_free);
	if (outs)
		g_ptr_array_unref(outs);
	outs = g_ptr_array_new_with_free_func(xfer_free);
	g_queue_clear_full(&bulk_in, item_free);
	g_queue_clear_full(&control_in, item_free);
	usbfake_open_result = 0;
	usbfake_claim_result = 0;
	usbfake_control_out_result = 0;
	usbfake_bulk_out_result = 0;
	usbfake_short_write = FALSE;
	usbfake_open_count = 0;
	usbfake_close_count = 0;
	usbfake_release_count = 0;
	usbfake_bulk_in_calls = 0;
	usbfake_bulk_in_gate = 0;
	seq = 0;
}

int usbfake_seq_next(void)
{
	return ++seq;
}

void usbfake_add_device(uint8_t bus, uint8_t addr, uint16_t vid,
	uint16_t pid, uint8_t port)
{
	struct fake_dev *d = g_malloc0(sizeof(*d));

	d->bus = bus;
	d->addr = addr;
	d->vid = vid;
	d->pid = pid;
	d->port = port;
	g_ptr_array_add(devices, d);
}

static void push(GQueue *q, int err, const uint8_t *data, size_t len)
{
	struct in_item *it = g_malloc0(sizeof(*it));

	it->err = err;
	if (!err) {
		it->data = g_byte_array_sized_new(len);
		g_byte_array_append(it->data, data, len);
	}
	g_queue_push_tail(q, it);
}

void usbfake_push_bulk_in(const uint8_t *data, size_t len)
{
	push(&bulk_in, 0, data, len);
}

void usbfake_push_bulk_in_error(int err)
{
	push(&bulk_in, err, NULL, 0);
}

/* Delivers the data, then reports LIBUSB_ERROR_TIMEOUT for that read. */
void usbfake_push_bulk_in_timed_out(const uint8_t *data, size_t len)
{
	push(&bulk_in, 0, data, len);
	((struct in_item *)g_queue_peek_tail(&bulk_in))->timed_out = TRUE;
}

/* A negative length queues that libusb error instead of a reply. */
void usbfake_push_control_in(const uint8_t *data, int len)
{
	push(&control_in, len < 0 ? len : 0, data, len < 0 ? 0 : len);
}

unsigned usbfake_out_count(void)
{
	return outs->len;
}

const struct usbfake_xfer *usbfake_out_get(unsigned i)
{
	return i < outs->len ? g_ptr_array_index(outs, i) : NULL;
}

unsigned usbfake_bulk_out_count(void)
{
	unsigned i, n = 0;

	for (i = 0; i < outs->len; i++)
		if (!usbfake_out_get(i)->control)
			n++;

	return n;
}

const struct usbfake_xfer *usbfake_bulk_out_get(unsigned n)
{
	const struct usbfake_xfer *x;
	unsigned i;

	for (i = 0; i < outs->len; i++) {
		x = usbfake_out_get(i);
		if (x->control)
			continue;
		if (n-- == 0)
			return x;
	}

	return NULL;
}

/* Bulk OUT transfers whose first byte is this opcode. */
unsigned usbfake_count_opcode(uint8_t opcode)
{
	const struct usbfake_xfer *x;
	unsigned i, n = 0;

	for (i = 0; i < outs->len; i++) {
		x = usbfake_out_get(i);
		if (!x->control && x->data->len && x->data->data[0] == opcode)
			n++;
	}

	return n;
}

size_t usbfake_bulk_in_pending(void)
{
	return g_queue_get_length(&bulk_in);
}

static void record(gboolean control, uint8_t request_type, uint8_t request,
	uint16_t value, uint16_t index, const uint8_t *data, size_t len)
{
	struct usbfake_xfer *x = g_malloc0(sizeof(*x));

	x->seq = usbfake_seq_next();
	x->control = control;
	x->request_type = request_type;
	x->request = request;
	x->value = value;
	x->index = index;
	x->data = g_byte_array_sized_new(len);
	if (len)
		g_byte_array_append(x->data, data, len);
	g_ptr_array_add(outs, x);
}

/* Serve up to len bytes from the head reply; a remainder stays queued. */
static int serve(GQueue *q, uint8_t *data, size_t len, size_t *served)
{
	struct in_item *it;
	size_t n;
	int err;
	gboolean timed_out;

	*served = 0;
	it = g_queue_peek_head(q);
	if (!it)
		return LIBUSB_ERROR_TIMEOUT;
	if (it->err) {
		err = it->err;
		item_free(g_queue_pop_head(q));
		return err;
	}
	n = MIN(len, it->data->len - it->off);
	memcpy(data, it->data->data + it->off, n);
	it->off += n;
	timed_out = it->timed_out;
	if (it->off >= it->data->len)
		item_free(g_queue_pop_head(q));
	*served = n;

	return timed_out ? LIBUSB_ERROR_TIMEOUT : 0;
}

int LIBUSB_CALL libusb_control_transfer(libusb_device_handle *dev_handle,
	uint8_t request_type, uint8_t bRequest, uint16_t wValue,
	uint16_t wIndex, unsigned char *data, uint16_t wLength,
	unsigned int timeout)
{
	size_t served;
	int ret;

	(void)dev_handle;
	(void)timeout;

	if (request_type & LIBUSB_ENDPOINT_IN) {
		record(TRUE, request_type, bRequest, wValue, wIndex, NULL, 0);
		ret = serve(&control_in, data, wLength, &served);
		return ret ? ret : (int)served;
	}

	record(TRUE, request_type, bRequest, wValue, wIndex, data, wLength);
	if (usbfake_control_out_result)
		return usbfake_control_out_result;

	return wLength;
}

int LIBUSB_CALL libusb_bulk_transfer(libusb_device_handle *dev_handle,
	unsigned char endpoint, unsigned char *data, int length,
	int *actual_length, unsigned int timeout)
{
	size_t served;
	int ret;

	(void)dev_handle;
	(void)timeout;

	if (endpoint & LIBUSB_ENDPOINT_IN) {
		usbfake_bulk_in_calls++;
		/* Like a device that answers only once it has been told to. */
		if (usbfake_bulk_out_count() < usbfake_bulk_in_gate) {
			*actual_length = 0;
			return LIBUSB_ERROR_TIMEOUT;
		}
		ret = serve(&bulk_in, data, (size_t)length, &served);
		*actual_length = (int)served;
		return ret;
	}

	record(FALSE, 0, endpoint, 0, 0, data, (size_t)length);
	if (usbfake_bulk_out_result) {
		*actual_length = 0;
		return usbfake_bulk_out_result;
	}
	*actual_length = usbfake_short_write ? length - 1 : length;

	return 0;
}

ssize_t LIBUSB_CALL libusb_get_device_list(libusb_context *ctx,
	libusb_device ***list)
{
	libusb_device **l;
	unsigned i;

	(void)ctx;

	l = g_malloc0((devices->len + 1) * sizeof(*l));
	for (i = 0; i < devices->len; i++)
		l[i] = g_ptr_array_index(devices, i);
	*list = l;

	return devices->len;
}

void LIBUSB_CALL libusb_free_device_list(libusb_device **list,
	int unref_devices)
{
	(void)unref_devices;
	g_free(list);
}

int LIBUSB_CALL libusb_get_device_descriptor(libusb_device *dev,
	struct libusb_device_descriptor *desc)
{
	const struct fake_dev *d = (const struct fake_dev *)dev;

	memset(desc, 0, sizeof(*desc));
	desc->idVendor = d->vid;
	desc->idProduct = d->pid;

	return 0;
}

uint8_t LIBUSB_CALL libusb_get_bus_number(libusb_device *dev)
{
	return ((const struct fake_dev *)dev)->bus;
}

uint8_t LIBUSB_CALL libusb_get_device_address(libusb_device *dev)
{
	return ((const struct fake_dev *)dev)->addr;
}

int LIBUSB_CALL libusb_get_port_numbers(libusb_device *dev,
	uint8_t *port_numbers, int port_numbers_len)
{
	if (port_numbers_len < 1)
		return LIBUSB_ERROR_OVERFLOW;
	port_numbers[0] = ((const struct fake_dev *)dev)->port;

	return 1;
}

int LIBUSB_CALL libusb_open(libusb_device *dev,
	libusb_device_handle **dev_handle)
{
	(void)dev;

	usbfake_open_count++;
	if (usbfake_open_result)
		return usbfake_open_result;
	*dev_handle = (libusb_device_handle *)&fake_handle;

	return 0;
}

void LIBUSB_CALL libusb_close(libusb_device_handle *dev_handle)
{
	(void)dev_handle;
	usbfake_close_count++;
}

int LIBUSB_CALL libusb_claim_interface(libusb_device_handle *dev_handle,
	int interface_number)
{
	(void)dev_handle;
	(void)interface_number;

	return usbfake_claim_result;
}

int LIBUSB_CALL libusb_release_interface(libusb_device_handle *dev_handle,
	int interface_number)
{
	(void)dev_handle;
	(void)interface_number;
	usbfake_release_count++;

	return 0;
}
