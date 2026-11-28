/* -*- mode: C; c-file-style: "gnu"; indent-tabs-mode: nil; -*- */

#include <config.h>

#ifdef HAVE_CANBERRA

#include "canberra.h"

static ca_context *canberra_context = NULL;

ca_context *
meta_canberra_context (void)
{
  if (canberra_context == NULL)
    {
      if (ca_context_create (&canberra_context) != CA_SUCCESS)
        canberra_context = NULL;
    }

  return canberra_context;
}

#endif /* HAVE_CANBERRA */
