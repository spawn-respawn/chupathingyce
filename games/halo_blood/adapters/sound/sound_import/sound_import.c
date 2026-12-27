/* Blood adapter for sound/sound_import/sound_import.c. The container
 * selection and dispatch policy lives in
 * games/halo_blood/sound/sound_import/sound_import.blood; this file only
 * owns file_reference reads and output marshalling. */
#include <stdlib.h>
#include "cseries.h"
#include "../../../../halo/sound/sound_import/sound_import.h"
#include "tag_files/files.h"
#include "../../../sound/sound_import/sound_import_abi.h"

static boolean sound_import_file_load(
	struct file_reference const *file,
	unsigned char **data,
	size_t *data_len)
{
	unsigned char *buffer;
	uint32_t size = 0;

	*data = NULL;
	*data_len = 0;
	if (file == NULL)
		return FALSE;
	if (!file_open((struct file_reference *)file, FLAG(_permission_read_bit)))
		return FALSE;
	if (!file_get_size(file, &size))
	{
		file_close((struct file_reference *)file);
		return FALSE;
	}
	buffer = (unsigned char *)malloc(size > 0 ? (size_t)size : (size_t)1);
	if (buffer == NULL)
	{
		file_close((struct file_reference *)file);
		return FALSE;
	}
	if (size > 0 && !file_read_from_position(file, 0, size, buffer))
	{
		free(buffer);
		file_close((struct file_reference *)file);
		return FALSE;
	}
	file_close((struct file_reference *)file);
	*data = buffer;
	*data_len = (size_t)size;
	return TRUE;
}

boolean sound_file_info_get(
	struct sound_file_info *info,
	struct file_reference const *file)
{
	unsigned char *data = NULL;
	size_t data_len = 0;
	boolean result;

	if (!sound_import_file_load(file, &data, &data_len))
		return FALSE;
	result = chupa_blood_halo_sound_file_info_get(
		data, data_len,
		(struct chupa_halo_sound_file_info *)info,
		info != NULL ? (size_t)1 : (size_t)0);
	free(data);
	return result;
}

boolean sound_raw_sample_data_get(
	struct file_reference const *file,
	struct sound_file_info const *info,
	int32_t *size,
	void *data)
{
	unsigned char *file_data = NULL;
	size_t file_data_len = 0;
	boolean result;

	if (!sound_import_file_load(file, &file_data, &file_data_len))
		return FALSE;
	result = chupa_blood_halo_sound_raw_sample_data_get(
		file_data, file_data_len,
		(const struct chupa_halo_sound_file_info *)info,
		info != NULL ? (size_t)1 : (size_t)0,
		size, size != NULL ? (size_t)1 : (size_t)0,
		(uint8_t *)data,
		data != NULL ? file_data_len : (size_t)0);
	free(file_data);
	return result;
}
