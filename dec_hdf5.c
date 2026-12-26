/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / HDF5 and NetCDF-4 reader filter.
 *
 *  It reads the array to be drawn and passes it on as a small NetCDF classic
 *  file: the drawing is the work of the filter that takes those (scigrid).
 *
 *  hdf5_read.c, hdf5_grid.c and sci_*.c have no GPAC dependency, see scigrid.h.
 */

#include <gpac/filters.h>
#include <gpac/constants.h>

#include "scigrid.h"

typedef struct
{
	GF_FilterPid *ipid, *opid;
	GF_FilterPacket *dst;
	Bool done;
} GF_HDF5DmxCtx;

static GF_Err hdf5dmx_configure_pid(GF_Filter *filter, GF_FilterPid *pid, Bool is_remove)
{
	GF_HDF5DmxCtx *ctx = (GF_HDF5DmxCtx *)gf_filter_get_udta(filter);

	if (is_remove)
	{
		if (ctx->opid)
		{
			gf_filter_pid_remove(ctx->opid);
			ctx->opid = NULL;
		}
		ctx->ipid = NULL;
		return GF_OK;
	}
	if (!gf_filter_pid_check_caps(pid))
		return GF_NOT_SUPPORTED;

	ctx->ipid = pid;
	gf_filter_pid_set_framing_mode(pid, GF_TRUE);

	if (!ctx->opid)
		ctx->opid = gf_filter_pid_new(filter);
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STREAM_TYPE, &PROP_UINT(GF_STREAM_FILE));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_FILE_EXT, &PROP_STRING("nc"));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_MIME, &PROP_STRING("application/x-netcdf"));
	return GF_OK;
}

static Bool hdf5dmx_process_event(GF_Filter *filter, const GF_FilterEvent *evt)
{
	return GF_FALSE;
}

static unsigned char *output_room(void *udta, size_t size)
{
	GF_HDF5DmxCtx *ctx = (GF_HDF5DmxCtx *)udta;
	u8 *data = NULL;
	ctx->dst = gf_filter_pck_new_alloc(ctx->opid, (u32)size, &data);
	return ctx->dst ? data : NULL;
}

static GF_Err hdf5dmx_process(GF_Filter *filter)
{
	GF_FilterPacket *pck;
	const u8 *data;
	u32 size;
	char info[256];
	int res;
	GF_HDF5DmxCtx *ctx = (GF_HDF5DmxCtx *)gf_filter_get_udta(filter);

	if (ctx->done)
		return GF_EOS;
	pck = gf_filter_pid_get_packet(ctx->ipid);
	if (!pck)
	{
		if (gf_filter_pid_is_eos(ctx->ipid))
		{
			gf_filter_pid_set_eos(ctx->opid);
			return GF_EOS;
		}
		return GF_OK;
	}
	data = gf_filter_pck_get_data(pck, &size);
	if (!data)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_IO_ERR;
	}

	ctx->done = GF_TRUE;
	ctx->dst = NULL;
	res = hdf5_to_netcdf(data, size, output_room, ctx, info);
	gf_filter_pid_drop_packet(ctx->ipid);
	if (res != SCI_OK && ctx->dst)
		gf_filter_pck_discard(ctx->dst);

	switch (res)
	{
	case SCI_OK:
		GF_LOG(GF_LOG_INFO, GF_LOG_CONTAINER, ("[HDF5Dmx] Reading %s\n", info));
		break;
	case SCI_ERR_MEMORY:
		return GF_OUT_OF_MEM;
	case SCI_ERR_VARIANT:
	case SCI_ERR_FILTER:
	case SCI_ERR_EMPTY:
		GF_LOG(GF_LOG_ERROR, GF_LOG_CONTAINER, ("[HDF5Dmx] Not supported: %s\n", info));
		return GF_NOT_SUPPORTED;
	default:
		GF_LOG(GF_LOG_ERROR, GF_LOG_CONTAINER, ("[HDF5Dmx] Truncated or malformed file: %s\n", info));
		return GF_NON_COMPLIANT_BITSTREAM;
	}

	gf_filter_pck_set_framing(ctx->dst, GF_TRUE, GF_TRUE);
	gf_filter_pck_set_sap(ctx->dst, GF_FILTER_SAP_1);
	gf_filter_pck_send(ctx->dst);
	gf_filter_pid_set_eos(ctx->opid);
	return GF_EOS;
}

static const GF_FilterCapability HDF5DmxCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_FILE_EXT, "h5|hdf5|he5|nc4"),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_MIME, "application/x-hdf5|application/vnd.hdf.hdf5|application/x-netcdf4"),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
};

GF_FilterRegister HDF5DmxRegister = {
	.name = "hdf5dmx",
	GF_FS_SET_DESCRIPTION("HDF5 and NetCDF-4 reader")
		GF_FS_SET_HELP("This filter reads the largest array of an HDF5 or NetCDF-4 file, or the picture it holds, and passes it on as NetCDF classic for the filter that draws it.")
			.private_size = sizeof(GF_HDF5DmxCtx),
	SETCAPS(HDF5DmxCaps),
	.configure_pid = hdf5dmx_configure_pid,
	.process = hdf5dmx_process,
	.process_event = hdf5dmx_process_event,
};

const GF_FilterRegister *EMSCRIPTEN_KEEPALIVE hdf5dmx_register(GF_FilterSession *session)
{
	return &HDF5DmxRegister;
}

#include "filter_register.h"
__attribute__((constructor))
void register_hdf5dmx(void)
{
	gf_filter_auto_register("hdf5dmx", hdf5dmx_register);
}
