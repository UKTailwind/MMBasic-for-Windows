/* (core/Src/Loader.c's LoaderModuleLoad: the module in fname loaded in slot, its stack and its C library's heap in blocks of Windows', not of
   MMBasic's heap; so SQL's database and a program run beside each other) */
const void *LoaderModuleLoad(int slot, char *fname, uint32_t heap, const void *basic) {
    ldmod_t *m = &ldmod[slot];
    cmm2img_header h;
    const cmm2xip_header *x;
    const cmm2mod_head *t;
    uint32_t stack;
    char *sp;
    if(m->head && !strcasecmp(m->name, fname)) return m->head;
    LoaderModuleDrop(slot);
    if(strlen(fname) >= sizeof(m->name)) error("Invalid file name");
    memset(&h, 0, sizeof(h));
    x = WinModLoad(slot, fname, &h);
    if(heap == 0) heap = slot == LOADER_MOD_SQL ? 64 << 20 : h.heap_min ? h.heap_min : LD_MOD_HEAP;
    if(slot != LOADER_MOD_SQL) heap *= 2;                           // (a pointer is twice the size)
    heap = (heap + 7) & ~7;
    stack = WinAppStack(h.stack_size);
    if((sp = WinModMemory(slot, stack, 0)) == NULL || (m->start.heap = WinModMemory(slot, heap, 1)) == NULL) {
        LoaderModuleDrop(slot);
        error("$ needs % KB", fname, (int)((stack + heap) / 1024));
    }
    m->start.svc = &ldsvc;
    m->start.argc = 0;
    m->start.argv = NULL;
    m->start.heap_size = heap;
    m->start.heap2 = NULL;
    m->start.heap2_size = 0;
    m->start.base = x->data_start;
    m->start.basic = basic;
    m->sp = (uint32_t)(uintptr_t)sp + stack;
    m->size = x->data_load - x->data_start;                         // (a file it opens from its start is its own)
    t = ((const cmm2mod_head *(*)(cmm2img_start *))LoaderModFnIn(slot, (void *)(uintptr_t)x->entry))(&m->start);
    if(t == NULL || t->magic != CMM2MOD_MAGIC) { LoaderModuleDrop(slot); error("$ is not a module", fname); }
    m->head = t;
    strcpy(m->name, fname);
    return t;
}
