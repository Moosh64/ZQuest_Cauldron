#ifndef ZC_DIALOG_CHEATCODES_H
#define ZC_DIALOG_CHEATCODES_H

#include <gui/dialog.h>
#include <gui/checkbox.h>
#include <gui/text_field.h>
#include <functional>
#include <string_view>

void call_legacyopt_dialog();
void clear_legacy_rules();

/* Note: The string_views passed to setCheatCodes will include
 * null terminators.
 */
class LegacyOptDialog: public GUI::Dialog<LegacyOptDialog>
{
public:
	enum class message { REFR_INFO, CREATE_INIT_DATA, EDIT_INIT_DATA, OK, CANCEL };

	LegacyOptDialog();

	std::shared_ptr<GUI::Widget> view() override;
	bool handleMessage(const GUI::DialogMessage<message>& msg);

private:
	byte legacy_rules_temp[QUESTRULES_NEW_SIZE];
};

#endif
