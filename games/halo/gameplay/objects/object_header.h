#ifndef HALO_OBJECT_HEADER_H
#define HALO_OBJECT_HEADER_H

/* datum is borrowed until resize, compaction, deletion or restore. */
struct object_header_datum
{
	short identifier;
	unsigned char flags;
	unsigned char type;
	short cluster_index;
	short data_size;
	struct object_datum *datum;
};

#endif
