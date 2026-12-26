/*
CIRCULAR_QUEUE.H

header included in hcex build.
*/

#ifndef __CIRCULAR_QUEUE_H
#define __CIRCULAR_QUEUE_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct circular_queue
{
	char const *name;
	uint32_t signature;
	int32_t read_offset;
	int32_t write_offset;
	int32_t buffer_size;
	byte *buffer;
};

/* ---------- prototypes/CIRCULAR_QUEUE.C */

void circular_queue_reset(
	struct circular_queue *queue);
struct circular_queue *circular_queue_new(
	char const *name,
	int32_t buffer_size);
void circular_queue_delete(
	struct circular_queue *queue);
int32_t circular_queue_size(
	struct circular_queue *queue);
int32_t circular_queue_free_space(
	struct circular_queue *queue);
boolean circular_queue_queue_data(
	struct circular_queue *queue,
	void const *data,
	int32_t data_size);
boolean circular_queue_dequeue_data(
	struct circular_queue *queue,
	void *data,
	int32_t data_size,
	boolean advance);

/* ---------- globals */

/* ---------- public code */

#endif // __CIRCULAR_QUEUE_H
