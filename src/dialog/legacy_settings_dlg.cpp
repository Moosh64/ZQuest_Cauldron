#include "base/dmap.h"
#include "base/util.h"
#include "base/initdata.h"
#include "dialog/info.h"
#include "legacy_settings_dlg.h"
#include "alertfunc.h"
#include "base/process_management.h"
#include "zc/zelda.h"
#include "zq/zq_class.h"
#include "gui/builder.h"
#include "zc_list_data.h"
#include "subscr.h"
#include <fmt/format.h>
#include <filesystem>

#ifdef __EMSCRIPTEN__
#include "base/emscripten_utils.h"
#endif

int32_t onSave();
int32_t onSaveAs();
extern char *filepath;
extern bool saved, autosaved, first_save;

static std::vector<std::string> test_init_data;

static const GUI::ListData subscreenlist
{
	{ "Original", ssdtOLD },
	{ "New Subscreen", ssdtNEWSUBSCR },
	{ "Revision 2", ssdtREV2 }
};

#define LEGACYRULES_VERSION 1
#define LEGACYRULES_CONDENSED_SIZE 5

extern byte LegacySubscreen;
extern byte legacy_rules[QUESTRULES_NEW_SIZE];

std::string qst_cfg_header_from_path(std::string path);

void get_legacy_qrs_list(std::vector<int32_t> &result)
{
	std::vector<int32_t> legacy_qrs_list = { dr_999RUPEEWALLET, dr_24HEART, dr_VIEWMAP, dr_CONTINUEFULL, dr_SPRSILVERARROW, dr_SPRGOLDARROW, dr_SPRMAGICBRANG, dr_SPRFIREBRANG,
											dr_KEEPOLD, dr_NOCLOCK, dr_TEMPCLOCK, dr_BREAKSHIELD, dr_LINKEDCOMBOS, dr_DONGOFIX, dr_MAGICWAND, dr_MAGICCANDLE,
											dr_MAGICBOOTS, dr_ROPENOFLASH, dr_BUBBLENOFLASH, dr_GHINIBLINK, dr_WEAPONANIMFIX, dr_TRANSGHINI2, dr_NOMELEEGRAB };
	for (int32_t qr : legacy_qrs_list)
	{
		result.push_back(qr);
	}
}

bool has_legacy_rules()
{
	std::string qst_cfg_header = qst_cfg_header_from_path(filepath);
	std::string legacy_rules_string = zc_get_config(qst_cfg_header.c_str(), "legacy_rules", "");
	if (legacy_rules_string == "")
		return false;
	return false;
}

// Copy legacy rules from a buffer
void copy_legacy_rules_from(byte* buf)
{
	std::vector<int32_t> legacy_qrs_list;
	get_legacy_qrs_list(legacy_qrs_list);

	clear_legacy_rules();
	for (int32_t i = 0; i < legacy_qrs_list.size(); ++i)
	{
		set_bit(legacy_rules, legacy_qrs_list[i], get_bit(buf, legacy_qrs_list[i]));
	}
}

// Save legacy rules to the config file
void save_legacy_rules()
{
	std::vector<int32_t> legacy_qrs_list;
	get_legacy_qrs_list(legacy_qrs_list);

	byte legacy_buf[LEGACYRULES_CONDENSED_SIZE];
	memset(legacy_buf, 0, LEGACYRULES_CONDENSED_SIZE);

	vector<string> tokens;

	tokens.push_back(fmt::format("VERSION={}", LEGACYRULES_VERSION));
	tokens.push_back(fmt::format("subscreen={}", LegacySubscreen));
	for (int32_t i = 0; i < legacy_qrs_list.size(); ++i)
	{
		if (get_bit(legacy_rules, legacy_qrs_list[i]))
		{
			set_bit(legacy_buf, i, true);
		}
	}
	for (int32_t i = 0; i < LEGACYRULES_CONDENSED_SIZE; ++i)
	{
		tokens.push_back(fmt::format("qr[{}]={}", i, legacy_buf[i]));
	}
	std::string serialized = fmt::format("{}", fmt::join(tokens, " "));

	std::string qst_cfg_header = qst_cfg_header_from_path(filepath);
	if (qst_cfg_header == "")
		return;
	zc_set_config(qst_cfg_header.c_str(), "legacy_rules", serialized.c_str());
}

// Load legacy rules from the config file
bool load_legacy_rules()
{
	std::vector<int32_t> legacy_qrs_list;
	get_legacy_qrs_list(legacy_qrs_list);

	std::string qst_cfg_header = qst_cfg_header_from_path(filepath);
	std::string legacy_rules_string = zc_get_config(qst_cfg_header.c_str(), "legacy_rules", "");
	if (legacy_rules_string == "")
		return false;

	vector<string> tokens;
	util::split(legacy_rules_string, tokens, ' ');

	byte temp_sub = 0;
	byte legacy_buf[LEGACYRULES_CONDENSED_SIZE];
	memset(legacy_buf, 0, LEGACYRULES_CONDENSED_SIZE);

	int32_t version;
	for (string token : tokens)
	{
		vector<string> kv;
		util::split(token, kv, '=');
		if (kv.size() != 2)
			return false;

		int32_t val = std::strtol(kv[1].data(), nullptr, 10);
		if (kv[0] == "VERSION")
		{
			version = val;
			continue;
		}

		if (kv[0] == "subscreen")
		{
			temp_sub = val;
			continue;
		}

		bool is_array = kv[0].find('[') != string::npos;
		string key = kv[0];
		vector<int> index;
		if (is_array)
		{
			vector<string> name_index;
			util::split(kv[0], name_index, '[');

			errno = 0;
			for (int q = 1; q < name_index.size(); ++q)
				index.push_back(std::strtol(name_index[q].data(), nullptr, 10));
			if (errno)
				return false;
			key = name_index[0];
		}

		#define ARRAY_PROP(name, name2) if (key == name) \
		{ \
			if(index[0] >= sizeof(name2)/sizeof(name2[0])) return false; \
			name2[index[0]] = val; \
			continue; \
		}
		ARRAY_PROP("qr", legacy_buf)
		#undef ARRAY_PROP
	}

	clear_legacy_rules();
	LegacySubscreen = temp_sub;
	for (int32_t i = 0; i < legacy_qrs_list.size(); ++i)
	{
		set_bit(legacy_rules, legacy_qrs_list[i], get_bit(legacy_buf, i));
	}

	return true;
}

// Clear the legacy rules array
void clear_legacy_rules()
{
	memset(legacy_rules, 0, QUESTRULES_NEW_SIZE);
}

void call_legacyopt_dialog()
{
	if(!first_save) //Require quest file is saved (i.e. not 'Untitled' fresh from File->New)
	{
		return;
	}

	LegacyOptDialog().show();
}

std::string qst_cfg_header_from_path(std::string path);

LegacyOptDialog::LegacyOptDialog()
{}

std::shared_ptr<GUI::Widget> LegacyOptDialog::view()
{
	using namespace GUI::Builder;
	using namespace GUI::Props;

	load_legacy_rules();
	memcpy(legacy_rules_temp, legacy_rules, QUESTRULES_NEW_SIZE);

	return Window(
		title = "Legacy Options",
		info = "These settings are for features that were replaced or removed from the editor since older versions of ZC. They'll only be referenced when saving as 1.92, and are saved to the config file rather than the quest itself. If you're working collaboratively you'll need to share these to keep them synced between multiple instances.",
		onClose = message::CANCEL,
		Column(
			Label(text = "WARNING: These settings exist to emulate older version behavior\nand will saved to zquest.cfg rather than this quest file."),
			Rows<2>(
				Label(text = "Subscreen:"),
				DropDownList(data = subscreenlist,
					fitParent = true,
					selectedValue = LegacySubscreen,
					onSelectFunc = [&](int32_t val)
					{
						LegacySubscreen = val;
					}
				)
			),
			ScrollingPane(targHeight = 400_px,
				Rows<2>(
					INFOBTN_EX("Starts Link with a max rupee capacity of 999. Does NOT give the wallet item or set the starting rupee amount.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "999 Rupees From Start", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_999RUPEEWALLET),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_999RUPEEWALLET, state);
						}
					),
					INFOBTN_EX("Caps Link's heart containers at 24 instead of 16.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "24 Heart Containers", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_24HEART),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_24HEART, state);
						}
					),
					INFOBTN_EX("Enables Spacebar Map.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "View Overworld Map", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_VIEWMAP),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_VIEWMAP, state);
						}
					),
					INFOBTN_EX("First load and contine fully fill the health bar. This will completely ignore the settings in init data.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Continue w/ Full Life", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_CONTINUEFULL),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_CONTINUEFULL, state);
						}
					),
					INFOBTN_EX("Use the silver arrow sparkle sprite.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Silver Arrow Sparkles", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_SPRSILVERARROW),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_SPRSILVERARROW, state);
						}
					),
					INFOBTN_EX("Use the gold arrow sparkle sprite.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Gold Arrow Sparkles", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_SPRGOLDARROW),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_SPRGOLDARROW, state);
						}
					),
					INFOBTN_EX("Use the magic boomerang sparkle sprite.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Magic Boomerang Sparkles", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_SPRMAGICBRANG),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_SPRMAGICBRANG, state);
						}
					),
					INFOBTN_EX("Use the fire boomerang sparkle sprite.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Fire Boomerang Sparkles", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_SPRFIREBRANG),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_SPRFIREBRANG, state);
						}
					),
					INFOBTN_EX("Keep lower level items if you lose one... Does this even do anything?", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Can Keep Old Items", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_KEEPOLD),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_KEEPOLD, state);
						}
					),
					INFOBTN_EX("Removes clocks from the item pool.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "No Random Clocks", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_NOCLOCK),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_NOCLOCK, state);
						}
					),
					INFOBTN_EX("Clocks time out.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Temporary Clocks", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_TEMPCLOCK),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_TEMPCLOCK, state);
						}
					),
					INFOBTN_EX("The hammer can break darknut shields.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Breakable Shields", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_BREAKSHIELD),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_BREAKSHIELD, state);
						}
					),
					INFOBTN_EX("Dodongos use the sprite CSet used by digdoggers insetad of CSet 8.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Dodongo Color Fix", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_DONGOFIX),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_DONGOFIX, state);
						}
					),
					INFOBTN_EX("Stair warp hitboxes will be linked to those below them. Else you can slip through on half tiles.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Linked Combos", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_LINKEDCOMBOS),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_LINKEDCOMBOS, state);
						}
					),
					INFOBTN_EX("Wand uses magic.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Wand Uses Magic", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_MAGICWAND),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_MAGICWAND, state);
						}
					),
					INFOBTN_EX("Candle uses magic.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Candle Uses Magic", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_MAGICCANDLE),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_MAGICCANDLE, state);
						}
					),
					INFOBTN_EX("Check this if you're a horrible person.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Boots Use Magic", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_MAGICBOOTS),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_MAGICBOOTS, state);
						}
					),
					INFOBTN_EX("Makes the Rope 2 not flash.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Rope 2 Doesn't Flash", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_ROPENOFLASH),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_ROPENOFLASH, state);
						}
					),
					INFOBTN_EX("Makes bubbles not flash.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Bubbles Don't Flash", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_BUBBLENOFLASH),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_BUBBLENOFLASH, state);
						}
					),
					INFOBTN_EX("Makes Ghini 2 blink.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Ghini 2 Blinks", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_GHINIBLINK),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_GHINIBLINK, state);
						}
					),
					INFOBTN_EX("I see no indication that this ever did anything.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Weapon Animation Fix", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_WEAPONANIMFIX),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_WEAPONANIMFIX, state);
						}
					),
					INFOBTN_EX("Makes Ghini 2 translucent.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "Translucent Ghini 2", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_TRANSGHINI2),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_TRANSGHINI2, state);
						}
					),
					INFOBTN_EX("Sword doesn't grab pickup items.", hAlign = 1.0, forceFitH = true),
					Checkbox(text = "No Melee Weapon Grabbing", fitParent = true,
						checked = get_bit(legacy_rules_temp, dr_NOMELEEGRAB),
						onToggleFunc = [&](bool state)
						{
							set_bit(legacy_rules_temp, dr_NOMELEEGRAB, state);
						}
					)
				)
			),
			Row(
				vAlign = 1.0,
				spacing = 2_em,
				Button(
					text = "OK",
					minwidth = 90_px,
					onClick = message::OK,
					focused = true),
				Button(
					text = "Cancel",
					minwidth = 90_px,
					onClick = message::CANCEL)
			)
		)
	);
}

bool LegacyOptDialog::handleMessage(const GUI::DialogMessage<message>& msg)
{
	switch(msg.message)
	{
		case message::OK:
			memcpy(legacy_rules, legacy_rules_temp, QUESTRULES_NEW_SIZE);
			save_legacy_rules();
			return true;

		case message::CANCEL:
			return true;
	}
	return false;
}
