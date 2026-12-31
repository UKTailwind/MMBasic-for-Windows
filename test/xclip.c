/* for test/xwin.py: another program with a clipboard. xclip put (its text from stdin, till killed or another has it) | get TARGET (to stdout) */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
/* "xclip wm": as little of a desktop's window manager as SDL needs for full screen and the size of a title (30 above, 5 round it) */
static int Quiet(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }
static int Manager(Display *d) {
    Window root = DefaultRootWindow(d), me = XCreateSimpleWindow(d, root, 0, 0, 1, 1, 0, 0, 0), w; XEvent e; XWindowAttributes a, was = {0}; long f[4] = {5, 5, 30, 5};
#define A(n) XInternAtom(d, n, 0)
    Atom st = A("_NET_WM_STATE"), full = A("_NET_WM_STATE_FULLSCREEN"), ext = A("_NET_FRAME_EXTENTS"), chk = A("_NET_SUPPORTING_WM_CHECK"), has[4] = {st, full, ext, chk}; long area[4]; int W = DisplayWidth(d, 0), H = DisplayHeight(d, 0);
    XSetErrorHandler(Quiet); area[0] = 0; area[1] = 0; area[2] = W; area[3] = H - 40;       /* (a bar of 40 at the bottom) */
    XChangeProperty(d, root, chk, XA_WINDOW, 32, 0, (void *)&me, 1); XChangeProperty(d, me, chk, XA_WINDOW, 32, 0, (void *)&me, 1); XChangeProperty(d, me, A("_NET_WM_NAME"), A("UTF8_STRING"), 8, 0, (void *)"tiny", 4);
    XChangeProperty(d, root, A("_NET_SUPPORTED"), XA_ATOM, 32, 0, (void *)has, 4); XChangeProperty(d, root, A("_NET_WORKAREA"), XA_CARDINAL, 32, 0, (void *)area, 4);
    XSelectInput(d, root, SubstructureRedirectMask | SubstructureNotifyMask); XSync(d, 0); puts("ok"); fflush(stdout);
    for(;;) {
        XNextEvent(d, &e);
        if(e.type == MapRequest) { w = e.xmaprequest.window; XChangeProperty(d, w, ext, XA_CARDINAL, 32, 0, (void *)f, 4); XMapWindow(d, w); XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime); }
        else if(e.type == ConfigureRequest) { XConfigureRequestEvent *q = &e.xconfigurerequest; XWindowChanges c = {q->x + f[0], q->y + f[2], q->width, q->height, q->border_width, q->above, q->detail}; XConfigureWindow(d, q->window, q->value_mask, &c); }
        else if(e.type == ClientMessage && e.xclient.message_type == st && (Atom)e.xclient.data.l[1] == full) {
            w = e.xclient.window;
            if(e.xclient.data.l[0]) { XGetWindowAttributes(d, w, &a); if(a.width != W) was = a; XChangeProperty(d, w, st, XA_ATOM, 32, 0, (void *)&full, 1); XMoveResizeWindow(d, w, 0, 0, W, H); }
            else { XDeleteProperty(d, w, st); XMoveResizeWindow(d, w, was.x, was.y, was.width, was.height); }
        }
        XFlush(d);
    }
}
int main(int c, char **v) {
    static char t[2000000]; int n = 0, k; Display *d = XOpenDisplay(NULL); if(!d) return 2;
    Window w = XCreateSimpleWindow(d, DefaultRootWindow(d), 0, 0, 1, 1, 0, 0, 0); Atom clip = XInternAtom(d, "CLIPBOARD", 0), u = XInternAtom(d, "UTF8_STRING", 0), tg = XInternAtom(d, "TARGETS", 0), me = XInternAtom(d, "ME", 0); XEvent e;
    if(!strcmp(v[1], "wm")) return Manager(d);
    if(!strcmp(v[1], "put")) {
        while((k = read(0, t + n, sizeof(t) - n)) > 0) n += k;
        XSetSelectionOwner(d, clip, w, CurrentTime); XFlush(d); puts("ok"); fflush(stdout);
        for(;;) {
            XNextEvent(d, &e); if(e.type == SelectionClear) return 0; if(e.type != SelectionRequest) continue;
            XSelectionRequestEvent *q = &e.xselectionrequest; XEvent a = {0}; Atom has[2] = {tg, u};
            a.xselection.type = SelectionNotify; a.xselection.requestor = q->requestor; a.xselection.selection = q->selection; a.xselection.target = q->target; a.xselection.time = q->time;
            if(q->target == tg) XChangeProperty(d, q->requestor, q->property, XA_ATOM, 32, 0, (void *)has, 2), a.xselection.property = q->property;
            else if(q->target == u) XChangeProperty(d, q->requestor, q->property, u, 8, 0, (void *)t, n), a.xselection.property = q->property;
            XSendEvent(d, q->requestor, 0, 0, &a); XFlush(d);
        }
    }
    XConvertSelection(d, clip, XInternAtom(d, v[2], 0), me, w, CurrentTime); XFlush(d); alarm(4);
    do XNextEvent(d, &e); while(e.type != SelectionNotify);
    if(!e.xselection.property) return 1;
    Atom ty; int f; unsigned long m, left; unsigned char *p;
    XGetWindowProperty(d, w, me, 0, 1 << 28, 0, AnyPropertyType, &ty, &f, &m, &left, &p); fwrite(p, 1, m * f / 8, stdout);
    return 0;
}
