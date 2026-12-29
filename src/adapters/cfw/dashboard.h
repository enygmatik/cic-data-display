#ifndef CIC_DASHBOARD_H
#define CIC_DASHBOARD_H
/* Monitoring and Session peaks on hmi_dashboard: a picture and a list with two columns, and on Monitoring an icon
 * for each category. It needs our change to CFW, cfw/hmi_dashboard.patch. Without it, both are plain lists. */
#include <cicfw/module.h>
struct App;
void dashboard_load(struct App *);                      /* on the reader worker, it reads files */
int dashboard_open(struct App *, const char *title);    /* from a press only: 0 if this CFW cannot show it */
void dashboard_draw(struct App *);                      /* the pictures, from rows() */
int dashboard_outdated(const struct App *);             /* another picture is due */
int dashboard_category(struct App *, uint32_t action);  /* 1 if an icon was pushed */
#endif
