// Movimiento de mobs con el CharacterMovement del motor
static int l_mob_init(lua_State* l) {
    ArkMob* m = mob_get(l);
    if (!m) return 0;
    alignas(16) unsigned char p[512] = {0};
    mob_call(m->actor, "/Script/Engine.Pawn:SpawnDefaultController", p);
    if (!m->model) return 0;
    float v[3] = {(float)luaL_checknumber(l, 2), (float)luaL_checknumber(l, 3), (float)luaL_checknumber(l, 4) - 88.f};
    memset(p, 0, sizeof p); memcpy(p, v, sizeof v);
    mob_call(m->model, "/Script/Engine.Actor:K2_SetActorLocation", p);
    struct { void* parent; uint64_t socket; uint8_t loc, rot, scale; bool weld; } a = {m->actor, 0, 1, 1, 1, false};
    memset(p, 0, sizeof p); memcpy(p, &a, sizeof a);
    mob_call(m->model, "/Script/Engine.Actor:K2_AttachToActor", p);
    return 0;
}
static int l_mob_input(lua_State* l) {
    ArkMob* m = mob_get(l);
    if (!m) return 0;
    float dx = (float)luaL_checknumber(l, 2), dy = (float)luaL_checknumber(l, 3);
    alignas(16) unsigned char p[512] = {0};
    float in[4] = {dx, dy, 0.f, (float)luaL_checknumber(l, 4)};
    memcpy(p, in, sizeof in);
    mob_call(m->actor, "/Script/Engine.Pawn:AddMovementInput", p);
    float r[3] = {0.f, __builtin_atan2f(dy, dx) * 57.29578f, 0.f};
    memset(p, 0, sizeof p); memcpy(p, r, sizeof r);
    mob_call(m->actor, "/Script/Engine.Actor:K2_SetActorRotation", p);
    return 0;
}
static const char* ARK_MOVE_LUA = R"lua(
local reg, goals = ark.register_mob, {}
function ark.mob_goto(id, x, y) goals[id] = {x, y} end
function ark.register_mob(name, def)
  if def.walk then
    def.base = def.base or "/Script/Engine.Character"
    def.tick = 0
    local user, homes = def.on_tick, {}
    local speed, range = def.walk, def.range or 2000
    def.on_tick = function(id, dt)
      local x, y, z = ark.mob_pos(id)
      if type(x) == "table" then x, y, z = x.x or x[1], x.y or x[2], x.z or x[3] end
      if x then
        if not homes[id] then homes[id] = {x, y}; ark._mob_init(id, x, y, z) end
        local h = homes[id]
        local g = goals[id] or {h[1] + math.random(-range, range), h[2] + math.random(-range, range)}
        goals[id] = g
        local dx, dy = g[1] - x, g[2] - y
        local d = math.sqrt(dx * dx + dy * dy)
        if d < 100 then goals[id] = nil
        else ark._mob_input(id, dx / d, dy / d, math.min(speed / 600, 1)) end
      end
      if user then user(id, dt) end
    end
  end
  return reg(name, def)
end
)lua";
static void ark_move(lua_State* L) {
    lua_getglobal(L, "ark");
    lua_pushcfunction(L, l_mob_init); lua_setfield(L, -2, "_mob_init");
    lua_pushcfunction(L, l_mob_input); lua_setfield(L, -2, "_mob_input");
    lua_pop(L, 1);
    if (luaL_dostring(L, ARK_MOVE_LUA) != LUA_OK) { mlog("movimiento: %s", lua_tostring(L, -1)); lua_pop(L, 1); }
}
