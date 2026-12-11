#define SEC_TO_MS(seconds) seconds * 1000000 //TODO FIX

int get_sec1(int old, int cur) {
	if (old > cur) { return cur + (60 - old); }
	return cur - old;
};

KLDR_DATA_TABLE_ENTRY* get_module_entry(LIST_ENTRY* list, const char* name) {
    for (LIST_ENTRY* entry = list->Flink; entry != list; entry = entry->Flink) {
        KLDR_DATA_TABLE_ENTRY* module = CONTAINING_RECORD(entry, KLDR_DATA_TABLE_ENTRY, InLoadOrderLinks);
        if (module && ((fstring<wchar_t>*)module->BaseImageName.Buffer)->compare(name, true, true)) {
            return module;
        }
    }

    return nullptr;
}