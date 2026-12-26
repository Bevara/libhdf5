/*
 *  The array to be drawn, taken out of an HDF5 file and written as NetCDF
 *  classic (CDF-5): the variable alone, with one value per pixel.
 *
 *  A grid is written as 64-bit floating point, unpacked, NaN where a value is
 *  missing. Two coordinate variables, "y" and "x", say which way it is turned
 *  when it has to be: y grows with the rows when the first one is the
 *  southernmost, x falls with the columns when they go from east to west.
 *  A picture is written as bytes, rows x columns x 3.
 *
 *  https://docs.unidata.ucar.edu/netcdf-c/current/file_format_specifications.html
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scigrid.h"

enum { NC_CHAR = 2, NC_DOUBLE = 6, NC_UBYTE = 7, NC_DIMENSION = 10, NC_VARIABLE = 11, NC_ATTRIBUTE = 12 };

/* The header is written twice: to nowhere for its size, then for good. */
typedef struct
{
	unsigned char *p;
	uint64_t at;
} Out;

static void put(Out *o, uint64_t v, int n)
{
	while (n--)
	{
		if (o->p)
			o->p[o->at] = (unsigned char)(n < 8 ? v >> 8 * n : 0);
		o->at++;
	}
}

static void put_text(Out *o, const char *s, size_t len)
{
	put(o, len, 8);
	if (o->p)
		memcpy(o->p + o->at, s, len);
	o->at += len;
	put(o, 0, (int)(-o->at & 3));
}

static void put_double(Out *o, double x)
{
	uint64_t b;
	memcpy(&b, &x, 8);
	put(o, b, 8);
}

typedef struct
{
	const char *name;
	int ndims;
	uint32_t dim[3];
	uint32_t type;
	char axis; /* of a coordinate */
	uint64_t bytes, begin;
} NcVar;

static void header(Out *o, const char *const *dim_names, const uint64_t *dims, int ndims, const NcVar *vars, int nvars)
{
	int i, d;
	put(o, 0x43444605, 4); /* "CDF", 5 */
	put(o, 0, 8);          /* no records */
	put(o, NC_DIMENSION, 4);
	put(o, (uint64_t)ndims, 8);
	for (i = 0; i < ndims; i++)
	{
		put_text(o, dim_names[i], strlen(dim_names[i]));
		put(o, dims[i], 8);
	}
	put(o, 0, 12); /* no attributes of the file */
	put(o, NC_VARIABLE, 4);
	put(o, (uint64_t)nvars, 8);
	for (i = 0; i < nvars; i++)
	{
		const NcVar *v = &vars[i];
		put_text(o, v->name, strlen(v->name));
		put(o, (uint64_t)v->ndims, 8);
		for (d = 0; d < v->ndims; d++)
			put(o, v->dim[d], 8);
		if (v->axis)
		{
			put(o, NC_ATTRIBUTE, 4);
			put(o, 1, 8);
			put_text(o, "axis", 4);
			put(o, NC_CHAR, 4);
			put_text(o, &v->axis, 1);
		}
		else if (v->type == NC_DOUBLE)
		{
			put(o, NC_ATTRIBUTE, 4);
			put(o, 1, 8);
			put_text(o, "_FillValue", 10);
			put(o, NC_DOUBLE, 4);
			put(o, 1, 8);
			put_double(o, NAN);
		}
		else
		{
			/* a picture, even of a single row, which would pass for a grid */
			put(o, NC_ATTRIBUTE, 4);
			put(o, 1, 8);
			put_text(o, "CLASS", 5);
			put(o, NC_CHAR, 4);
			put_text(o, "IMAGE", 5);
		}
		put(o, v->type, 4);
		put(o, v->bytes, 8);
		put(o, v->begin, 8);
	}
}

/* Where each variable begins, then the whole header. */
static int lay_out(Out *o, const char *const *dim_names, const uint64_t *dims, int ndims, NcVar *vars, int nvars,
                   unsigned char *(*room)(void *udta, size_t size), void *udta)
{
	int i;
	uint64_t at;
	memset(o, 0, sizeof(*o));
	header(o, dim_names, dims, ndims, vars, nvars);
	at = o->at;
	for (i = 0; i < nvars; i++)
	{
		vars[i].begin = at;
		at += vars[i].bytes;
	}
	if (at > 0x7FFFFFFF)
		return SCI_ERR_MEMORY;
	o->p = room(udta, (size_t)at);
	if (!o->p)
		return SCI_ERR_MEMORY;
	o->at = 0;
	header(o, dim_names, dims, ndims, vars, nvars);
	return SCI_OK;
}

static int write_grid(const SciGrid *g, unsigned char *(*room)(void *udta, size_t size), void *udta)
{
	static const char *const names[] = {"y", "x"};
	uint64_t dims[2] = {g->rows, g->cols}, i, n = (uint64_t)g->rows * g->cols;
	NcVar vars[3];
	Out o;
	int nvars = 1, e;

	memset(vars, 0, sizeof(vars));
	vars[0].name = g->name;
	vars[0].ndims = 2;
	vars[0].dim[1] = 1;
	vars[0].type = NC_DOUBLE;
	vars[0].bytes = n * 8;
	if (g->flip_rows)
	{
		vars[nvars].name = names[0];
		vars[nvars].axis = 'Y';
		vars[nvars++].bytes = dims[0] * 8;
	}
	if (g->flip_cols)
	{
		vars[nvars].name = names[1];
		vars[nvars].axis = 'X';
		vars[nvars].dim[0] = 1;
		vars[nvars++].bytes = dims[1] * 8;
	}
	for (e = 1; e < nvars; e++)
	{
		vars[e].ndims = 1;
		vars[e].type = NC_DOUBLE;
	}
	e = lay_out(&o, names, dims, 2, vars, nvars, room, udta);
	if (e != SCI_OK)
		return e;
	for (i = 0; i < n; i++)
		put_double(&o, g->values[i]);
	if (g->flip_rows)
		for (i = 0; i < dims[0]; i++)
			put_double(&o, (double)i);
	if (g->flip_cols)
		for (i = 0; i < dims[1]; i++)
			put_double(&o, -(double)i);
	return SCI_OK;
}

static int write_picture(const char *name, const SciPicture *pic, unsigned char *(*room)(void *udta, size_t size), void *udta)
{
	static const char *const names[] = {"y", "x", "rgb"};
	uint64_t dims[3] = {pic->height, pic->width, 3}, n = (uint64_t)pic->width * pic->height * 3;
	NcVar v = {name, 3, {0, 1, 2}, NC_UBYTE, 0, n + (-n & 3), 0};
	Out o;
	int e = lay_out(&o, names, dims, 3, &v, 1, room, udta);
	if (e != SCI_OK)
		return e;
	memcpy(o.p + o.at, pic->rgb, (size_t)n);
	memset(o.p + o.at + n, 0, (size_t)(v.bytes - n));
	return SCI_OK;
}

int hdf5_to_netcdf(const unsigned char *data, size_t size, unsigned char *(*room)(void *udta, size_t size), void *udta, char info[256])
{
	SciFile f;
	const SciVar *v;
	SciGrid g;
	SciPicture pic;
	int e;

	memset(&f, 0, sizeof(f));
	memset(&g, 0, sizeof(g));
	memset(&pic, 0, sizeof(pic));
	info[0] = 0;
	f.data = data;
	f.size = size;
	f.info = info;
	e = sci_hdf5_open(&f);
	if (e == SCI_OK)
	{
		v = sci_choose_var(&f);
		if (!v)
		{
			snprintf(info, 256, "no array of numbers with two dimensions");
			e = SCI_ERR_EMPTY;
		}
		else if ((e = f.check(&f, v, sci_var_total(v))) != SCI_OK)
			;
		else if (sci_is_picture(v))
		{
			e = sci_draw_picture(&f, v, &pic);
			if (e == SCI_OK)
				e = write_picture(v->name, &pic, room, udta);
			else if (pic.info[0])
				snprintf(info, 256, "%s", pic.info);
		}
		else
		{
			e = sci_read_grid(&f, v, 0, &g);
			if (e == SCI_OK)
				e = write_grid(&g, room, udta);
		}
		if (e == SCI_OK)
			snprintf(info, 256, "%s", v->name);
	}
	sci_close(&f);
	free(g.values);
	free(pic.rgb);
	if (e != SCI_OK && !info[0])
		snprintf(info, 256, "damaged or cut header");
	return e;
}
