#pragma once
#include "airy_diag.h"
#include "airy_metrics.h"
#include "airy_layout.h"
#define AIRY_TABS 7
extern const char *const airy_tab_names[AIRY_TABS];
void airy_v3_widget(int id,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,char *out,size_t n);
void airy_v3_page(int tab,int page,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,char *out,size_t n);
