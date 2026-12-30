/* Native Metal GPU backend for Blood: compile the same C implementation the
 * game uses (not a Blood rewrite) so both get identical behavior, including
 * mirrored viewport depth ranges for reversed-Z targets. */
#include "../../../../port/macos/metal/renderer/gpu_metal.m"
