#if defined _flute_menu_link_included
	#endinput
#endif
#define _flute_menu_link_included

// The site's in-game menu (PROTOCOL §8) rendered with AMXX newmenus: 7 items per page, label_short only,
// disabled/info lines greyed out, toggles as [ON]/[OFF]. Cached per player until the sync's
// menu_version changes or a menu.refresh action arrives. Exit on a sub-page goes back to its parent.

new g_menuDisabledCb = -1;
new g_menuActionItem[FLUTE_MAX_PLAYERS + 1][64];

public FluteMenuDisabledCb(id, menu, item)
{
	return ITEM_DISABLED;
}

stock FluteMenuForget(index)
{
	if (g_menuRoot[index] != EzInvalid_JSON)
	{
		ezjson_free(g_menuRoot[index]);
		g_menuRoot[index] = EzInvalid_JSON;
	}
	g_menuPage[index][0] = 0;
}

stock FluteMenuForgetAll()
{
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		FluteMenuForget(id);
	}
}

// Opens the menu at item openItem ("" = root, "core.settings" = settings page).
stock FluteCmdMenu(id, const openItem[])
{
	if (g_menuRoot[id] != EzInvalid_JSON)
	{
		new version[64];
		ezjson_object_get_string(g_menuRoot[id], "version", version, charsmax(version));
		if (!g_menuVersion[0] || equal(version, g_menuVersion))
		{
			FluteMenuShowPage(id, openItem);
			return;
		}
		FluteMenuForget(id);
	}
	if (!FlutePlayerCanCall(id))
	{
		return;
	}

	copy(g_menuPendingOpen[id], charsmax(g_menuPendingOpen[]), openItem);
	new route[384], identity[96], lang[8], name[64], qName[192];
	FluteIdentityQuery(g_steam[id], identity, charsmax(identity));
	get_user_name(id, name, charsmax(name));
	FluteSanitizeUtf8(name);
	FluteUrlEncode(name, qName, charsmax(qName));
	formatex(route, charsmax(route), "/menu?identity=%s&name=%s", identity, qName);
	get_user_info(id, "lang", lang, charsmax(lang));
	if (strlen(lang) == 2 && isalpha(lang[0]) && isalpha(lang[1]))
	{
		strtolower(lang);
		format(route, charsmax(route), "%s&locale=%s", route, lang);
	}
	new ud[FLUTE_UD_SIZE];
	FluteUserData(ud, FluteReq_Menu, id);
	FluteApiRequest("GET", route, "FluteOnMenu", EzInvalid_JSON, ud, sizeof(ud));
}

public FluteOnMenu(EzHttpRequest:request)
{
	new ud[FLUTE_UD_SIZE], error[64], EzJSON:root, EzJSON:data;
	new bool:alive = FluteUserDataPlayer(request, ud);
	FluteReadResponse(request, root, data, error, charsmax(error));
	new id = ud[1];
	if (alive)
	{
		if (error[0] || !ezjson_is_object(data))
		{
			if (!error[0])
			{
				copy(error, charsmax(error), "bad_response");
			}
			FluteChatApiError(id, error);
		}
		else if (ezjson_object_has_value(data, "enabled") && !ezjson_object_get_bool(data, "enabled"))
		{
			// Switched off by the admin: hide the menu commands until a sync says otherwise.
			g_menuEnabled = false;
			FluteChat(id, "%L", id, "FLUTE_MENU_EMPTY");
		}
		else
		{
			FluteMenuForget(id);
			g_menuRoot[id] = ezjson_deep_copy(data);
			FluteMenuShowPage(id, g_menuPendingOpen[id]);
		}
	}
	FluteFreeResponse(root, data);
}

// Depth-first search for an item by id; returns a handle the caller frees, or EzInvalid_JSON.
stock EzJSON:FluteMenuFind(EzJSON:node, const itemId[])
{
	new id[64];
	ezjson_object_get_string(node, "id", id, charsmax(id));
	if (equal(id, itemId))
	{
		return ezjson_deep_copy(node);
	}
	new EzJSON:items = ezjson_object_get_value(node, "items");
	new EzJSON:found = EzInvalid_JSON;
	if (ezjson_is_array(items))
	{
		for (new i = 0, n = ezjson_array_get_count(items); i < n && found == EzInvalid_JSON; i++)
		{
			new EzJSON:child = ezjson_array_get_value(items, i);
			if (ezjson_is_object(child))
			{
				found = FluteMenuFind(child, itemId);
			}
			ezjson_free(child);
		}
	}
	if (items != EzInvalid_JSON)
	{
		ezjson_free(items);
	}
	return found;
}

// Id of the page that contains itemId ("" when itemId is the root or unknown).
stock bool:FluteMenuParentOf(EzJSON:node, const itemId[], parent[], maxlen)
{
	new EzJSON:items = ezjson_object_get_value(node, "items");
	new bool:found;
	if (ezjson_is_array(items))
	{
		new id[64];
		for (new i = 0, n = ezjson_array_get_count(items); i < n && !found; i++)
		{
			new EzJSON:child = ezjson_array_get_value(items, i);
			ezjson_object_get_string(child, "id", id, charsmax(id));
			if (equal(id, itemId))
			{
				ezjson_object_get_string(node, "id", parent, maxlen);
				found = true;
			}
			else if (ezjson_is_object(child))
			{
				found = FluteMenuParentOf(child, itemId, parent, maxlen);
			}
			ezjson_free(child);
		}
	}
	if (items != EzInvalid_JSON)
	{
		ezjson_free(items);
	}
	return found;
}

stock FluteMenuLabel(EzJSON:item, output[], maxlen)
{
	ezjson_object_get_string(item, "label_short", output, maxlen);
	if (!output[0])
	{
		ezjson_object_get_string(item, "label", output, maxlen);
	}
	FluteSanitizeUtf8(output);
	FluteTruncate(output, FLUTE_MENU_TITLE_LEN);
}

stock FluteMenuShowPage(id, const pageId[])
{
	new EzJSON:tree = ezjson_object_get_value(g_menuRoot[id], "root");
	if (!ezjson_is_object(tree))
	{
		if (tree != EzInvalid_JSON)
		{
			ezjson_free(tree);
		}
		FluteChat(id, "%L", id, "FLUTE_MENU_EMPTY");
		return;
	}

	new EzJSON:page = pageId[0] ? FluteMenuFind(tree, pageId) : ezjson_deep_copy(tree);
	ezjson_free(tree);
	new type[16];
	if (page != EzInvalid_JSON)
	{
		ezjson_object_get_string(page, "type", type, charsmax(type));
	}
	if (page == EzInvalid_JSON || !equal(type, "page"))
	{
		if (page != EzInvalid_JSON)
		{
			ezjson_free(page);
		}
		if (pageId[0])
		{
			FluteMenuShowPage(id, "");
		}
		return;
	}

	new title[96], itemId[64];
	FluteMenuLabel(page, title, charsmax(title));
	ezjson_object_get_string(page, "id", g_menuPage[id], charsmax(g_menuPage[]));
	new menu = menu_create(title, "FluteMenuHandler");

	new EzJSON:items = ezjson_object_get_value(page, "items");
	new count = ezjson_is_array(items) ? ezjson_array_get_count(items) : 0;
	for (new i = 0; i < count; i++)
	{
		new EzJSON:item = ezjson_array_get_value(items, i);
		new label[FLUTE_MENU_TITLE_LEN * 4 + 1], text[256];
		ezjson_object_get_string(item, "type", type, charsmax(type));
		ezjson_object_get_string(item, "id", itemId, charsmax(itemId));
		FluteMenuLabel(item, label, charsmax(label));

		if (equal(type, "info"))
		{
			FluteMenuAddInfo(menu, item);
		}
		else if (equal(type, "toggle"))
		{
			formatex(text, charsmax(text), "%s %s", ezjson_object_get_bool(item, "value") ? "[ON]" : "[OFF]", label);
			menu_additem(menu, text, itemId, 0, ezjson_object_get_bool(item, "disabled") ? g_menuDisabledCb : -1);
		}
		else if (ezjson_object_get_bool(item, "disabled"))
		{
			new why[64];
			ezjson_object_get_string(item, "reason", why, charsmax(why));
			FluteSanitizeUtf8(why);
			FluteTruncate(why, 40);
			if (why[0])
			{
				formatex(text, charsmax(text), "%s (%s)", label, why);
			}
			else
			{
				copy(text, charsmax(text), label);
			}
			menu_additem(menu, text, itemId, 0, g_menuDisabledCb);
		}
		else
		{
			menu_additem(menu, label, itemId);
		}
		ezjson_free(item);
	}
	if (items != EzInvalid_JSON)
	{
		ezjson_free(items);
	}
	ezjson_free(page);

	if (!count)
	{
		new empty[64];
		formatex(empty, charsmax(empty), "%L", id, "FLUTE_MENU_EMPTY");
		menu_additem(menu, empty, "", 0, g_menuDisabledCb);
	}

	new exitName[32], backName[32], nextName[32];
	formatex(exitName, charsmax(exitName), "%L", id, pageId[0] && !equal(pageId, "root") ? "FLUTE_MENU_BACK" : "FLUTE_MENU_EXIT");
	formatex(backName, charsmax(backName), "%L", id, "FLUTE_MENU_PREV");
	formatex(nextName, charsmax(nextName), "%L", id, "FLUTE_MENU_NEXT");
	menu_setprop(menu, MPROP_EXITNAME, exitName);
	menu_setprop(menu, MPROP_BACKNAME, backName);
	menu_setprop(menu, MPROP_NEXTNAME, nextName);
	menu_display(id, menu);
}

// Info text is never cut (PROTOCOL §8.2): wrapped at spaces into several disabled lines.
stock FluteMenuAddInfo(menu, EzJSON:item)
{
	new text[512], line[FLUTE_MENU_WRAP * 4 + 1];
	ezjson_object_get_string(item, "label", text, charsmax(text));
	FluteSanitizeUtf8(text);
	new start;
	while (text[start])
	{
		while (text[start] == ' ')
		{
			start++;
		}
		if (!text[start])
		{
			break;
		}
		new take = FluteUtf8Offset(text[start], FLUTE_MENU_WRAP);
		if (text[start + take])
		{
			// Not the last piece: break at the last space inside the window when there is one.
			new cut = take;
			while (cut > 0 && text[start + cut] != ' ')
			{
				cut--;
			}
			if (cut > 0)
			{
				take = cut;
			}
		}
		copy(line, min(take, charsmax(line)), text[start]);
		menu_additem(menu, line, "", 0, g_menuDisabledCb);
		start += take;
	}
}

public FluteMenuHandler(id, menu, item)
{
	if (item == MENU_EXIT)
	{
		menu_destroy(menu);
		new parent[64];
		if (FluteIsValidClient(id) && g_menuRoot[id] != EzInvalid_JSON && g_menuPage[id][0])
		{
			new EzJSON:tree = ezjson_object_get_value(g_menuRoot[id], "root");
			if (ezjson_is_object(tree) && FluteMenuParentOf(tree, g_menuPage[id], parent, charsmax(parent)))
			{
				FluteMenuShowPage(id, parent);
			}
			if (tree != EzInvalid_JSON)
			{
				ezjson_free(tree);
			}
		}
		return PLUGIN_HANDLED;
	}

	new itemId[64], name[8], access, callback;
	menu_item_getinfo(menu, item, access, itemId, charsmax(itemId), name, charsmax(name), callback);
	menu_destroy(menu);
	if (!itemId[0] || g_menuRoot[id] == EzInvalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	new EzJSON:tree = ezjson_object_get_value(g_menuRoot[id], "root");
	new EzJSON:selected = FluteMenuFind(tree, itemId);
	ezjson_free(tree);
	if (selected == EzInvalid_JSON)
	{
		return PLUGIN_HANDLED;
	}

	new type[16], actionType[16], confirmText[128];
	ezjson_object_get_string(selected, "type", type, charsmax(type));
	ezjson_object_get_string(selected, "action.type", actionType, charsmax(actionType), true);
	ezjson_object_get_string(selected, "action.text", confirmText, charsmax(confirmText), true);
	new bool:value = ezjson_object_get_bool(selected, "value");
	ezjson_free(selected);

	if (equal(type, "page"))
	{
		FluteMenuShowPage(id, itemId);
	}
	else if (equal(type, "toggle"))
	{
		FluteMenuPost(id, itemId, false, value ? 0 : 1);
	}
	else if (equal(actionType, "confirm"))
	{
		copy(g_menuActionItem[id], charsmax(g_menuActionItem[]), itemId);
		g_menuConfirmValue[id] = -1;
		FluteMenuConfirm(id, confirmText);
	}
	else
	{
		FluteMenuPost(id, itemId, false, -1);
	}
	return PLUGIN_HANDLED;
}

// value: -1 none, 0/1 toggle target.
stock FluteMenuPost(id, const itemId[], bool:confirmed, value)
{
	if (!FlutePlayerCanCall(id))
	{
		return;
	}
	copy(g_menuActionItem[id], charsmax(g_menuActionItem[]), itemId);
	g_menuConfirmValue[id] = value;

	new requestId[33];
	FluteRandomHex(requestId, 32);
	new EzJSON:body = ezjson_init_object();
	FluteSetIdentity(body, "identity", g_steam[id]);
	ezjson_object_set_string(body, "item_id", itemId);
	new EzJSON:payload = ezjson_init_object();
	ezjson_object_set_string(payload, "request_id", requestId);
	if (confirmed)
	{
		ezjson_object_set_bool(payload, "confirmed", true);
	}
	if (value >= 0)
	{
		ezjson_object_set_bool(payload, "value", value == 1);
	}
	ezjson_object_set_value(body, "payload", payload);
	ezjson_free(payload);

	new ud[FLUTE_UD_SIZE];
	FluteUserData(ud, FluteReq_MenuAction, id);
	FluteApiRequest("POST", "/menu/action", "FluteOnMenuAction", body, ud, sizeof(ud));
	ezjson_free(body);
}

public FluteOnMenuAction(EzHttpRequest:request)
{
	new ud[FLUTE_UD_SIZE], error[64], EzJSON:root, EzJSON:data;
	new bool:alive = FluteUserDataPlayer(request, ud);
	FluteReadResponse(request, root, data, error, charsmax(error));
	new id = ud[1];
	if (!alive)
	{
		FluteFreeResponse(root, data);
		return;
	}

	if (error[0])
	{
		if (equal(error, "unknown_menu_item") || equal(error, "menu_item_disabled"))
		{
			// The menu changed under the player: show them the fresh one.
			FluteChat(id, "%L", id, "FLUTE_MENU_STALE");
			new page[64];
			copy(page, charsmax(page), g_menuPage[id]);
			FluteMenuForget(id);
			g_nextApiCall[id] = 0;
			FluteCmdMenu(id, page);
		}
		else if (equal(error, "feature_disabled"))
		{
			g_menuEnabled = false;
			FluteMenuForget(id);
			FluteChat(id, "%L", id, "FLUTE_MENU_EMPTY");
		}
		else if (equal(error, "insufficient_funds"))
		{
			FluteChat(id, "%L", id, "FLUTE_NO_FUNDS");
		}
		else
		{
			FluteChatApiError(id, error);
		}
		FluteFreeResponse(root, data);
		return;
	}

	new result[16], message[192], clean[176];
	ezjson_object_get_string(data, "result", result, charsmax(result));
	ezjson_object_get_string(data, "message", message, charsmax(message));
	FluteCleanText(message, clean, charsmax(clean));

	if (equal(result, "confirm"))
	{
		new text[128];
		ezjson_object_get_string(data, "confirm.text", text, charsmax(text), true);
		FluteMenuConfirm(id, text[0] ? text : clean);
		FluteFreeResponse(root, data);
		return;
	}

	if (clean[0])
	{
		FluteChat(id, "%s", clean);
	}

	new title[96], text[128];
	ezjson_object_get_string(data, "notify.title", title, charsmax(title), true);
	ezjson_object_get_string(data, "notify.text", text, charsmax(text), true);
	if (title[0] || text[0])
	{
		FluteShowTitle(id, title, text, 4, 0, 1);
	}

	new url[512];
	ezjson_object_get_string(data, "open_url.url", url, charsmax(url), true);
	FluteShowUrl(id, url);

	if (equal(result, "ok"))
	{
		// Delivery commands created by the action arrive with the next sync; ask for it now.
		FluteRequestEarlySync();
	}
	if (ezjson_object_get_bool(data, "refresh"))
	{
		new page[64];
		copy(page, charsmax(page), g_menuPage[id]);
		FluteMenuForget(id);
		g_nextApiCall[id] = 0;
		FluteCmdMenu(id, page);
	}
	FluteFreeResponse(root, data);
}

stock FluteMenuConfirm(id, const text[])
{
	new title[128], yes[32], no[32];
	copy(title, charsmax(title), text);
	FluteSanitizeUtf8(title);
	FluteTruncate(title, 120);
	if (!title[0])
	{
		formatex(title, charsmax(title), "%L", id, "FLUTE_CONFIRM_TITLE");
	}
	formatex(yes, charsmax(yes), "%L", id, "FLUTE_CONFIRM_YES");
	formatex(no, charsmax(no), "%L", id, "FLUTE_CONFIRM_NO");
	new menu = menu_create(title, "FluteConfirmHandler");
	menu_additem(menu, yes, "1");
	menu_additem(menu, no, "0");
	menu_setprop(menu, MPROP_EXIT, MEXIT_NEVER);
	menu_display(id, menu);
}

public FluteConfirmHandler(id, menu, item)
{
	new info[4], name[8], access, callback;
	if (item >= 0)
	{
		menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), callback);
	}
	menu_destroy(menu);
	if (info[0] == '1' && g_menuActionItem[id][0])
	{
		// A fresh request_id: the first post (that asked for confirmation) charged nothing.
		g_nextApiCall[id] = 0;
		FluteMenuPost(id, g_menuActionItem[id], true, g_menuConfirmValue[id]);
	}
	return PLUGIN_HANDLED;
}
