// SPDX-License-Identifier: GPL-2.0-only
/*
 * SM8550 (`kalama` v2 / `aston`) SMEM `SOCINFO` (`SMEM_HW_SW_BUILD_ID = 137`) reader
 * for `msm_kgsl.ko` (`socinfo_get_partinfo_chip_id`, `part_name`, `vulkan_id`, `feature_code`, `pcode`).
 */

#include <linux/kernel.h>
#include <linux/soc/qcom/smem.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/unaligned.h>
#include <soc/qcom/socinfo.h>

#define SM8550_SMEM_HW_SW_BUILD_ID 137
#define SM8550_PART_NAME_MAX 32
#define SM8550_SOCINFO_MAX_PARTS 32

struct sm8550_smem_socinfo {
	__le32 fmt;
	__le32 id;
	__le32 ver;
	char build_id[32];
	__le32 raw_id;
	__le32 raw_ver;
	__le32 hw_plat;
	__le32 plat_ver;
	__le32 accessory_chip;
	__le32 hw_plat_subtype;
	__le32 pmic_model;
	__le32 pmic_die_rev;
	__le32 pmic_model_1;
	__le32 pmic_die_rev_1;
	__le32 pmic_model_2;
	__le32 pmic_die_rev_2;
	__le32 foundry_id;
	__le32 serial_num;
	__le32 num_pmics;
	__le32 pmic_array_offset;
	__le32 chip_family;
	__le32 raw_device_family;
	__le32 raw_device_num;
	__le32 nproduct_id;
	char chip_id[32];
	__le32 num_clusters;
	__le32 ncluster_array_offset;
	__le32 num_subset_parts;
	__le32 nsubset_parts_array_offset;
	__le32 nmodem_supported;
	__le32 feature_code;
	__le32 pcode;
	__le32 npartnamemap_offset;
	__le32 nnum_partname_mapping;
};

static bool g_socinfo_parsed;
static u32 g_gpu_chip_id;
static u32 g_gpu_vulkan_id;
static char g_gpu_part_name[SM8550_PART_NAME_MAX];
static int g_feature_code = SOCINFO_FC_AB;
static int g_pcode = 1;

static void aston_parse_smem_socinfo(void)
{
	struct sm8550_smem_socinfo *info;
	size_t item_size = 0;
	u32 fmt, off, cnt, i;
	const u8 *base;

	if (g_socinfo_parsed)
		return;

	info = qcom_smem_get(QCOM_SMEM_HOST_ANY, SM8550_SMEM_HW_SW_BUILD_ID, &item_size);
	if (IS_ERR_OR_NULL(info) || item_size < sizeof(*info)) {
		/* Safe hardware fallback for OnePlus Ace 3 (SM8550 v2 / Adreno 740v2) */
		g_gpu_chip_id = 0x43050a01;
		g_gpu_vulkan_id = 0x43050a01;
		strscpy(g_gpu_part_name, "Adreno740v2", sizeof(g_gpu_part_name));
		g_socinfo_parsed = true;
		return;
	}

	fmt = le32_to_cpu(info->fmt);
	if (fmt >= 0x00000010) {
		g_feature_code = (int)le32_to_cpu(info->feature_code);
		g_pcode = (int)le32_to_cpu(info->pcode);
		off = le32_to_cpu(info->npartnamemap_offset);
		cnt = le32_to_cpu(info->nnum_partname_mapping);
		base = (const u8 *)info;
		if (cnt <= SM8550_SOCINFO_MAX_PARTS && off + cnt * (12 + SM8550_PART_NAME_MAX) <= item_size) {
			const u8 *ptr = base + off;
			for (i = 0; i < cnt; i++) {
				u32 ptype = get_unaligned_le32(ptr);
				u32 cid = get_unaligned_le32(ptr + 4);
				u32 vid = get_unaligned_le32(ptr + 8);
				if (ptype == SOCINFO_PART_GPU) {
					g_gpu_chip_id = cid;
					g_gpu_vulkan_id = vid;
					strscpy(g_gpu_part_name, (const char *)(ptr + 12), sizeof(g_gpu_part_name));
				}
				ptr += 12 + SM8550_PART_NAME_MAX;
			}
		}
	}
	if (!g_gpu_chip_id) {
		g_gpu_chip_id = 0x43050a01;
		g_gpu_vulkan_id = 0x43050a01;
		strscpy(g_gpu_part_name, "Adreno740v2", sizeof(g_gpu_part_name));
	}
	pr_info("kgsl-aston-socinfo: chip_id=0x%08x vk_id=0x%08x model=%s fc=0x%x pcode=0x%x\n",
		g_gpu_chip_id, g_gpu_vulkan_id, g_gpu_part_name, g_feature_code, g_pcode);
	g_socinfo_parsed = true;
}

uint32_t socinfo_get_partinfo_chip_id(unsigned int part_id)
{
	aston_parse_smem_socinfo();
	return (part_id == SOCINFO_PART_GPU) ? g_gpu_chip_id : 0;
}

char *socinfo_get_partinfo_part_name(unsigned int part_id)
{
	aston_parse_smem_socinfo();
	return (part_id == SOCINFO_PART_GPU && g_gpu_part_name[0]) ? g_gpu_part_name : NULL;
}

uint32_t socinfo_get_partinfo_vulkan_id(unsigned int part_id)
{
	aston_parse_smem_socinfo();
	return (part_id == SOCINFO_PART_GPU) ? g_gpu_vulkan_id : 0;
}

int socinfo_get_feature_code(void)
{
	aston_parse_smem_socinfo();
	return g_feature_code;
}

int socinfo_get_pcode(void)
{
	aston_parse_smem_socinfo();
	return g_pcode;
}
