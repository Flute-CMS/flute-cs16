#if defined _flute_menu_link_included
	#endinput
#endif
#define _flute_menu_link_included

// The site's in-game menu (PROTOCOL §8) as a plain show_menu text laid out by FluteMenuText. Cached per
// player until the sync's menu_version changes or a menu.refresh action arrives.

new g_menuActionItem[FLUTE_MAX_PLAYERS + 1][64];
new g_menuOffset[FLUTE_MAX_PLAYERS + 1];
new g_menuSlot[FLUTE_MAX_PLAYERS + 1][FLUTE_MENU_PER_PAGE][64];
new g_menuPendingOffset[FLUTE_MAX_PLAYERS + 1];

stock FluteMenuForget(index)
{
	if (g_menuRoot[index] != EzInvalid_JSON)
	{
		ezjson_free(g_menuRoot[index]);
		g_menuRoot[index] = EzInvalid_JSON;
	}
	g_menuPage[index][0] = 0;
	g_menuOffset[index] = 0;
}

stock FluteMenuForgetAll()
{
	for (new id = 1; id <= FLUTE_MAX_PLAYERS; id++)
	{
		FluteMenuForget(id);
	}
}

// Opens the menu at item openItem ("" = root, "core.settings" = settings page), on its page offset.
stock FluteCmdMenu(id, const openItem[], offset = 0)
{
	if (g_menuRoot[id] != EzInvalid_JSON)
	{
		new version[64];
		ezjson_object_get_string(g_menuRoot[id], "version", version, charsmax(version));
		if (!g_menuVersion[0] || equal(version, g_menuVersion))
		{
			FluteMenuShowPage(id, openItem, offset);
			return;
		}
		FluteMenuForget(id);
	}
	if (!FlutePlayerCanCall(id))
	{
		return;
	}

	copy(g_menuPendingOpen[id], charsmax(g_menuPendingOpen[]), openItem);
	g_menuPendingOffset[id] = offset;
	new route[384], identity[96], lang[8], name[64], qName[192];
	FluteIdentityQuery(g_idType[id], g_steam[id], identity, charsmax(identity));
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
			FluteMenuShowPage(id, g_menuPendingOpen[id], g_menuPendingOffset[id]);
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

stock FluteMenuShowPage(id, const pageId[], offset = 0)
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
		ezjson_free(tree);
		if (pageId[0])
		{
			FluteMenuShowPage(id, "");
		}
		return;
	}

	new title[96], parent[64];
	FluteMenuLabel(page, title, charsmax(title));
	ezjson_object_get_string(page, "id", g_menuPage[id], charsmax(g_menuPage[]));
	new bool:hasParent = FluteMenuParentOf(tree, g_menuPage[id], parent, charsmax(parent));
	ezjson_free(tree);

	new info[512], labels[FLUTE_MENU_PER_PAGE][FLUTE_MENU_TITLE_LEN * 4 + 1], sides[FLUTE_MENU_PER_PAGE][96];
	new bool:offs[FLUTE_MENU_PER_PAGE], options, shown, first = offset * FLUTE_MENU_PER_PAGE;
	new note[FLUTE_MENU_NOTE_LEN * 4 + 1];
	new EzJSON:items = ezjson_object_get_value(page, "items");
	new count = ezjson_is_array(items) ? ezjson_array_get_count(items) : 0;
	for (new i = 0; i < count; i++)
	{
		new EzJSON:item = ezjson_array_get_value(items, i);
		ezjson_object_get_string(item, "type", type, charsmax(type));
		if (equal(type, "info"))
		{
			FluteMenuInfoLines(item, info, charsmax(info));
		}
		else
		{
			if (options >= first && shown < FLUTE_MENU_PER_PAGE)
			{
				ezjson_object_get_string(item, "id", g_menuSlot[id][shown], charsmax(g_menuSlot[][]));
				FluteMenuLabel(item, labels[shown], charsmax(labels[]));
				offs[shown] = ezjson_object_get_bool(item, "disabled");
				FluteMenuSide(id, item, type, sides[shown], charsmax(sides[]));
				if (offs[shown])
				{
					FluteMenuAddReason(item, note, charsmax(note));
				}
				shown++;
			}
			options++;
		}
		ezjson_free(item);
	}
	if (items != EzInvalid_JSON)
	{
		ezjson_free(items);
	}
	ezjson_free(page);
	FluteTruncate(note, FLUTE_MENU_NOTE_LEN);

	new pages = max(1, (options + FLUTE_MENU_PER_PAGE - 1) / FLUTE_MENU_PER_PAGE);
	if (offset >= pages)
	{
		// The page shrank since the player opened it: show its last page instead.
		FluteMenuShowPage(id, g_menuPage[id], pages - 1);
		return;
	}
	g_menuOffset[id] = offset;

	new counter[16], nav[3][32], text[1024];
	if (pages > 1)
	{
		formatex(counter, charsmax(counter), "\R\d%d/%d", offset + 1, pages);
	}
	FluteMenuNavLabels(id, nav);
	new keys = FluteMenuText(text, charsmax(text), title, counter, info, labels, sides, offs, shown, nav, offset > 0 || hasParent, offset < pages - 1, note);
	show_menu(id, keys, text, -1, FLUTE_MENU_ID);
}

// Why a disabled row is locked goes to the one line under the title, each reason once (FluteMenuText).
stock FluteMenuAddReason(EzJSON:item, note[], maxlen)
{
	new reason[64];
	ezjson_object_get_string(item, "reason", reason, charsmax(reason));
	FluteSanitizeUtf8(reason);
	FluteAddUnique(note, maxlen, reason, FLUTE_MENU_NOTE_SEP);
}

// What the row shows on the right: page "»", toggle state or price. A disabled row shows nothing there.
stock FluteMenuSide(id, EzJSON:item, const type[], side[], maxlen)
{
	new text[64];
	side[0] = 0;
	if (ezjson_object_get_bool(item, "disabled"))
	{
		return;
	}
	if (equal(type, "page"))
	{
		copy(side, maxlen, "\R\d»");
	}
	else if (equal(type, "toggle"))
	{
		if (ezjson_object_get_bool(item, "value"))
		{
			formatex(side, maxlen, "\R\y[%L]", id, "FLUTE_MENU_ON");
		}
		else
		{
			formatex(side, maxlen, "\R\d[%L]", id, "FLUTE_MENU_OFF");
		}
	}
	else
	{
		ezjson_object_get_string(item, "price_label", text, charsmax(text));
		FluteSanitizeUtf8(text);
		FluteTruncate(text, FLUTE_MENU_SIDE_LEN);
		if (text[0])
		{
			formatex(side, maxlen, "\R\y[%s]", text);
		}
	}
}

stock FluteMenuNavLabels(id, nav[3][32])
{
	formatex(nav[0], charsmax(nav[]), "%L", id, "FLUTE_MENU_BACK");
	formatex(nav[1], charsmax(nav[]), "%L", id, "FLUTE_MENU_NEXT");
	formatex(nav[2], charsmax(nav[]), "%L", id, "FLUTE_MENU_EXIT");
}

// Info text is wrapped at spaces into white lines above the options; FluteMenuText drops trailing lines only
// when the menu would overflow the client buffer.
stock FluteMenuInfoLines(EzJSON:item, out[], maxlen)
{
	new text[512], line[FLUTE_MENU_WRAP * 4 + 1];
	ezjson_object_get_string(item, "label", text, charsmax(text));
	FluteSanitizeUtf8(text);
	new start, len = strlen(out);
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
		len += formatex(out[len], maxlen - len, "\w%s^n", line);
		start += take;
	}
}

// Keys 1-7 pick the slots on screen, 8 is back (previous page, then the parent page), 9 next, 0 exit.
public FluteMenuKey(id, key)
{
	if (key == 9 || g_menuRoot[id] == EzInvalid_JSON)
	{
		return PLUGIN_HANDLED;
	}
	if (key == 8)
	{
		FluteMenuShowPage(id, g_menuPage[id], g_menuOffset[id] + 1);
		return PLUGIN_HANDLED;
	}
	if (key == 7)
	{
		if (g_menuOffset[id] > 0)
		{
			FluteMenuShowPage(id, g_menuPage[id], g_menuOffset[id] - 1);
			return PLUGIN_HANDLED;
		}
		new parent[64], EzJSON:root = ezjson_object_get_value(g_menuRoot[id], "root");
		if (ezjson_is_object(root) && FluteMenuParentOf(root, g_menuPage[id], parent, charsmax(parent)))
		{
			FluteMenuShowPage(id, parent);
		}
		if (root != EzInvalid_JSON)
		{
			ezjson_free(root);
		}
		return PLUGIN_HANDLED;
	}

	new itemId[64];
	copy(itemId, charsmax(itemId), g_menuSlot[id][key]);
	new EzJSON:tree = ezjson_object_get_value(g_menuRoot[id], "root");
	new EzJSON:selected = itemId[0] ? FluteMenuFind(tree, itemId) : EzInvalid_JSON;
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
	FluteSetIdentity(body, "identity", g_idType[id], g_steam[id]);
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
			new page[64], offset = g_menuOffset[id];
			copy(page, charsmax(page), g_menuPage[id]);
			FluteMenuForget(id);
			g_nextApiCall[id] = 0;
			FluteCmdMenu(id, page, offset);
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
		new page[64], offset = g_menuOffset[id];
		copy(page, charsmax(page), g_menuPage[id]);
		FluteMenuForget(id);
		g_nextApiCall[id] = 0;
		FluteCmdMenu(id, page, offset);
	}
	FluteFreeResponse(root, data);
}

stock FluteMenuConfirm(id, const text[])
{
	new title[128], labels[2][32], sides[2][1], bool:offs[2], nav[3][32], menu[1024];
	copy(title, charsmax(title), text);
	FluteSanitizeUtf8(title);
	FluteTruncate(title, 120);
	if (!title[0])
	{
		formatex(title, charsmax(title), "%L", id, "FLUTE_CONFIRM_TITLE");
	}
	formatex(labels[0], charsmax(labels[]), "%L", id, "FLUTE_CONFIRM_YES");
	formatex(labels[1], charsmax(labels[]), "%L", id, "FLUTE_CONFIRM_NO");
	FluteMenuNavLabels(id, nav);
	new keys = FluteMenuText(menu, charsmax(menu), title, "", "", labels, sides, offs, 2, nav, true, false);
	show_menu(id, keys, menu, -1, FLUTE_CONFIRM_ID);
}

// 1 posts the confirmed action; 2 and 8 go back to the page the action was picked on.
public FluteConfirmKey(id, key)
{
	if (key == 0 && g_menuActionItem[id][0])
	{
		// A fresh request_id: the first post (that asked for confirmation) charged nothing.
		g_nextApiCall[id] = 0;
		FluteMenuPost(id, g_menuActionItem[id], true, g_menuConfirmValue[id]);
	}
	else if ((key == 1 || key == 7) && g_menuRoot[id] != EzInvalid_JSON)
	{
		FluteMenuShowPage(id, g_menuPage[id], g_menuOffset[id]);
	}
	return PLUGIN_HANDLED;
}
