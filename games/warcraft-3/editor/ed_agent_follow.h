/* Follow agent in the Agent panel. A spatial bridge command yields before it changes the document, so the
 * editor can show the approach and the target before each edit (docs/editor/agent-follow.md). */
#ifndef ed_agent_follow_h
#define ed_agent_follow_h

#include "ed_local.h"

void Ed_FollowInit(void);
float Ed_FollowWidth(void);
void Ed_FollowToggle(struct nk_context *nk);
void Ed_FollowBegin(cstring_t cmds);
void Ed_FollowChanged(void);
void Ed_FollowDraw(struct nk_command_buffer *out);
/* True when the caller must return before allocation, random draws or any other side effect. */
bool Ed_FollowPoint(float x, float y);
bool Ed_FollowObject(edLayer_t layer, uint32_t index);

#endif
