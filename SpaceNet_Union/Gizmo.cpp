// Transform gizmo for the selected vob (gizmo.c does the math and the hit tests).
// Off by default, toggled by the toolbar button through the "showGizmo" setting.
// The handles follow the current tool: VOB_TRANSLATE, VOB_ROTATE, VOB_ONEMODE (both).

namespace GOTHIC_ENGINE {

	static gizmo s_gizmo;
	static zCVob* s_gizmoVob = NULL;         // vob under the gizmo
	static gizmo_transform s_gizmoTransform; // its transform; kept between frames during a drag
	static gizmo_quat s_gizmoStartRot;       // at the start of the drag
	static zMAT4 s_gizmoStartTrafo;
	static bool s_gizmoCaptured = false;     // the left button went down on the gizmo

	static void GizmoReadVob(zCVob* vob)
	{
		const zMAT4& m = vob->trafoObjToWorld;
		float cm[16];

		for (int c = 0; c < 4; c++)
			for (int r = 0; r < 4; r++)
				cm[c * 4 + r] = m.v[r][c];

		gizmo_transform_from_matrix(&s_gizmoTransform, cm);

		s_gizmoStartTrafo = m;
		s_gizmoStartRot = s_gizmoTransform.orientation;
	}

	static void GizmoApplyTranslation(zCVob* vob)
	{
		const gizmo_vec3& p = s_gizmoTransform.position;
		HandleVobTranslation(vob, zVEC3(p.x, p.y, p.z));
	}

	static void GizmoApplyRotation(zCVob* vob)
	{
		// Only the change since the start of the drag is applied to the original
		// matrix, so whatever else it holds (scale, mirroring) survives
		gizmo_quat inv = s_gizmoStartRot;
		inv.x = -inv.x;
		inv.y = -inv.y;
		inv.z = -inv.z;

		gizmo_quat delta = gizmo_quat_mul(s_gizmoTransform.orientation, inv);
		zMAT4 trafo = s_gizmoStartTrafo;

		for (int c = 0; c < 3; c++)
		{
			gizmo_vec3 axis = { s_gizmoStartTrafo.v[0][c], s_gizmoStartTrafo.v[1][c], s_gizmoStartTrafo.v[2][c] };
			axis = gizmo_quat_rotate(delta, axis);

			trafo.v[0][c] = axis.x;
			trafo.v[1][c] = axis.y;
			trafo.v[2][c] = axis.z;
		}

		trafo.SetTranslation(vob->GetPositionWorld());

		theApp.updateMatrix.OnUpdateMatrix(vob);
		theApp.SetChangesWereMade(true);

		if (IsVobMover(vob))
		{
			vob->SetTrafoObjToWorld(trafo);
			return;
		}

		HandleVobRotationMatrix(vob, trafo);

		if (dynamic_cast<zCVobWaypoint*>(vob))
		{
			WayMovePoint(vob);
		}
	}

	// Vob the gizmo has to be shown for, or NULL
	static zCVob* GizmoGetTarget()
	{
		if (!theApp.options.GetIntVal("showGizmo") || theApp.g_bIsPlayingGame || theApp.isExit)
			return NULL;

		if (!ogame || !ogame->GetWorld() || !ogame->GetCamera() || !ogame->GetCamera()->connectedVob)
			return NULL;

		if (theApp.GetPickMode() != SWM_VOBS || theApp.filterMatWindowActive || theApp.camMan.cameraRun
			|| GetSelectedTool() == TM_BBOXEDIT)
			return NULL;

		zCVob* vob = theApp.GetSelectedVob();

		return vob && vob->GetHomeWorld() ? vob : NULL;
	}

	bool SpacerApp::IsGizmoCaptured()
	{
		return s_gizmoCaptured;
	}

	// The gizmo is on screen, so the keys must not move or rotate the vob
	bool SpacerApp::IsGizmoActive()
	{
		return s_gizmoVob != NULL;
	}

	// Runs before the rest of the input: a click that lands on the gizmo must not pick a vob
	void SpacerApp::UpdateGizmo()
	{
		static bool init = false;

		if (!init)
		{
			init = true;
			gizmo_init(&s_gizmo);
		}

		s_gizmo.cmd_count = 0;

		const bool focused = GameFocused();
		const int button = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;

		// ClearLMB() resets the engine state, so the system is asked whether the button is still held
		const bool down = focused && ((GetAsyncKeyState(button) & 0x8000) || zinput->GetMouseButtonPressedLeft());

		zCVob* vob = GizmoGetTarget();

		if (!vob)
		{
			s_gizmo.drag.id = 0;
			s_gizmo.candidate.id = 0;
			s_gizmoVob = NULL;
		}
		else
		{
			zCCamera* cam = ogame->GetCamera();
			const float w = (float)zrenderer->vid_xdim;
			const float h = (float)zrenderer->vid_ydim;
			const bool rmb = zinput->GetMouseButtonPressedRight() != 0; // camera control

			cam->Activate();

			// The same projection as zCCamera::Project
			float view[16];
			float proj[16] = { 0 };

			for (int c = 0; c < 4; c++)
				for (int r = 0; r < 4; r++)
					view[c * 4 + r] = cam->camMatrix.v[r][c];

			proj[0] = 2.0f * cam->viewDistanceX / w;
			proj[5] = 2.0f * cam->viewDistanceY / h;
			proj[8] = 2.0f * cam->vpData.xcenter / w - 1.0f;
			proj[9] = 1.0f - 2.0f * cam->vpData.ycenter / h;
			proj[10] = 1.0f;
			proj[11] = 1.0f;
			proj[14] = -cam->nearClipZ;

			gizmo_frame frame;
			memset(&frame, 0, sizeof frame);

			const bool allowed = TryPickMouse();

			frame.view = view;
			frame.proj = proj;
			frame.w = w;
			frame.h = h;
			frame.mouse_x = pickTryEntry.ax;
			frame.mouse_y = pickTryEntry.ay;
			frame.mouse_down = down;
			frame.mouse_over = focused && allowed && !rmb && !pickMenuActive
				&& frame.mouse_x >= 0 && frame.mouse_x < w && frame.mouse_y < h;
			frame.cancel = rmb;

			gizmo_begin(&s_gizmo, &frame);

			const SpacerToolMode tool = GetSelectedTool();

			// Two gizmos in one place, because their axes differ: the arrows follow the vob only
			// in the LOCAL mode, the rings turn together with the vob in every mode but WORLD.
			// Vobs are aligned in memory, so id + 1 is free.
			const uint32_t moveId = (uint32_t)vob;
			const uint32_t rotateId = moveId + 1;
			const bool wasUsing = gizmo_is_using_id(&s_gizmo, moveId) || gizmo_is_using_id(&s_gizmo, rotateId);

			if (!wasUsing || s_gizmoVob != vob)
			{
				GizmoReadVob(vob);
				s_gizmoVob = vob;
			}

			const gizmo_transform before = s_gizmoTransform;

			if (tool == TM_ROTATE || tool == TM_ONEMODE)
			{
				gizmo_manipulate(&s_gizmo, rotateId, tool == TM_ROTATE ? GIZMO_ROTATE | GIZMO_ROTATE_VIEW : GIZMO_ROTATE,
					theApp.rotMod == zMH_WORLD ? GIZMO_WORLD : GIZMO_LOCAL, &s_gizmoTransform);
			}

			if (tool != TM_ROTATE)
			{
				gizmo_manipulate(&s_gizmo, moveId, GIZMO_TRANSLATE,
					theApp.rotMod == zMH_LOCALE ? GIZMO_LOCAL : GIZMO_WORLD, &s_gizmoTransform);
			}

			if (!wasUsing && gizmo_is_using(&s_gizmo) && CheckIfVobBlocked(vob))
			{
				s_gizmo.drag.id = 0;
				s_gizmoTransform = before;
			}

			if (memcmp(&before.position, &s_gizmoTransform.position, sizeof before.position))
			{
				GizmoApplyTranslation(vob);
			}

			if (memcmp(&before.orientation, &s_gizmoTransform.orientation, sizeof before.orientation))
			{
				GizmoApplyRotation(vob);
			}

			if (s_gizmo.pressed && gizmo_is_over(&s_gizmo))
			{
				s_gizmoCaptured = true;
			}
		}

		if (!down)
		{
			s_gizmoCaptured = false;
		}

		if (s_gizmoCaptured)
		{
			zinput->ClearKey(MOUSE_LEFT);
			ClearLMB();
		}
	}

	// ---- drawing ----

	static zCTexture* s_gizmoTex = NULL;

	static zCOLOR GizmoColor(const gizmo_color& c, float alpha)
	{
		return zCOLOR((int)(c.r * 255.0f + 0.5f), (int)(c.g * 255.0f + 0.5f), (int)(c.b * 255.0f + 0.5f),
			(int)(c.a * alpha * 255.0f + 0.5f));
	}

	static void GizmoVertex(zTRndSimpleVertex& v, const gizmo_vec2& p, const zCOLOR& color)
	{
		v.pos = zVEC2(p.x, p.y);
		v.z = 1.0f;
		v.uv = zVEC2(0.5f, 0.5f);
		v.color = color;
	}

	// Offset of the outline at point i for a half width of 1, to the left of the direction of travel
	static gizmo_vec2 GizmoMiter(const gizmo_vec2* p, int count, int i, bool closed)
	{
		gizmo_vec2 n[2];
		int used = 0;

		for (int k = 0; k < 2; k++)
		{
			int a = i - 1 + k;
			int b = a + 1;

			if (closed)
			{
				a = (a + count) % count;
				b %= count;
			}
			else if (a < 0 || b >= count) continue;

			float dx = p[b].x - p[a].x;
			float dy = p[b].y - p[a].y;
			float len = sqrtf(dx * dx + dy * dy);

			if (len < 1e-4f) continue;

			n[used].x = dy / len;
			n[used].y = -dx / len;
			used++;
		}

		gizmo_vec2 res = { 0, 0 };

		if (used == 1) res = n[0];
		else if (used == 2)
		{
			float x = n[0].x + n[1].x;
			float y = n[0].y + n[1].y;
			float k = 2.0f / max(x * x + y * y, 0.5f); // limits the length at sharp corners

			res.x = x * k;
			res.y = y * k;
		}

		return res;
	}

	static void GizmoDrawLine(const gizmo_vec2* p, int count, bool closed, const gizmo_color& color, float thickness)
	{
		// Opaque in the middle and transparent at the edges: an anti-aliased line in one fan per segment
		const float half = max(thickness, 1.0f);
		const zCOLOR solid = GizmoColor(color, 1.0f);
		const zCOLOR clear = GizmoColor(color, 0.0f);

		for (int i = 0; i < (closed ? count : count - 1); i++)
		{
			int j = (i + 1) % count;
			gizmo_vec2 mi = GizmoMiter(p, count, i, closed);
			gizmo_vec2 mj = GizmoMiter(p, count, j, closed);

			gizmo_vec2 li = { p[i].x + mi.x * half, p[i].y + mi.y * half };
			gizmo_vec2 ri = { p[i].x - mi.x * half, p[i].y - mi.y * half };
			gizmo_vec2 lj = { p[j].x + mj.x * half, p[j].y + mj.y * half };
			gizmo_vec2 rj = { p[j].x - mj.x * half, p[j].y - mj.y * half };

			zTRndSimpleVertex v[6];
			GizmoVertex(v[0], p[i], solid);
			GizmoVertex(v[1], li, clear);
			GizmoVertex(v[2], lj, clear);
			GizmoVertex(v[3], p[j], solid);
			GizmoVertex(v[4], rj, clear);
			GizmoVertex(v[5], ri, clear);

			zrenderer->DrawPolySimple(s_gizmoTex, v, 6);
		}
	}

	static void GizmoDrawPolygon(const gizmo_vec2* p, int count, bool antialias, const gizmo_color& color)
	{
		const int MAX_VERTS = 8; // the renderer copies the vertices into a fixed buffer
		const zCOLOR solid = GizmoColor(color, 1.0f);
		const zCOLOR clear = GizmoColor(color, 0.0f);
		zTRndSimpleVertex v[MAX_VERTS];

		for (int first = 1; first + 1 < count; first += MAX_VERTS - 2)
		{
			int n = 0;
			GizmoVertex(v[n++], p[0], solid);

			for (int i = first; i < count && n < MAX_VERTS; i++)
			{
				GizmoVertex(v[n++], p[i], solid);
			}

			zrenderer->DrawPolySimple(s_gizmoTex, v, n);
		}

		if (!antialias) return;

		// One pixel of falloff outside. Polygons are clockwise on screen, so "left" is outside
		for (int i = 0; i < count; i++)
		{
			int j = (i + 1) % count;
			gizmo_vec2 mi = GizmoMiter(p, count, i, true);
			gizmo_vec2 mj = GizmoMiter(p, count, j, true);
			gizmo_vec2 oi = { p[i].x + mi.x, p[i].y + mi.y };
			gizmo_vec2 oj = { p[j].x + mj.x, p[j].y + mj.y };

			GizmoVertex(v[0], p[i], solid);
			GizmoVertex(v[1], oi, clear);
			GizmoVertex(v[2], oj, clear);
			GizmoVertex(v[3], p[j], solid);

			zrenderer->DrawPolySimple(s_gizmoTex, v, 4);
		}
	}

	static void GizmoDrawText(const gizmo_vec2& p, const char* utf8, const gizmo_color& color)
	{
		// The only non-ASCII character is the degree sign: C2 B0 in UTF-8, B0 in the game fonts
		char text[48];
		int n = 0;

		for (const char* s = utf8; *s && n < (int)sizeof text - 1; s++)
		{
			if ((unsigned char)*s != 0xC2) text[n++] = *s;
		}

		text[n] = 0;

		screen->SetFont("FONT_OLD_10_WHITE_HI.TGA");
		screen->SetFontColor(GizmoColor(color, 1.0f));
		screen->Print(screen->anx((int)p.x), screen->any((int)p.y), text);
		screen->SetFontColor(zCOLOR(255, 255, 255));
	}

	void SpacerApp::RenderGizmo()
	{
		if (!s_gizmo.cmd_count || !screen) return;

		if (!s_gizmoTex)
		{
			zSTRING name = "WHITE.TGA";
			s_gizmoTex = zCTexture::Load(name, 0);

			if (!s_gizmoTex) return;
		}

		const zTRnd_AlphaBlendFunc oldFunc = zrenderer->GetAlphaBlendFunc();
		const zTRnd_AlphaBlendSource oldSource = zrenderer->GetAlphaBlendSource();
		const zTRnd_ZBufferCmp oldCompare = zrenderer->GetZBufferCompare();
		const int oldWrite = zrenderer->GetZBufferWriteEnabled();

		zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
		zrenderer->SetAlphaBlendSource(zRND_ALPHA_SOURCE_MATERIAL);
		zrenderer->SetZBufferCompare(zRND_ZBUFFER_CMP_ALWAYS);
		zrenderer->SetZBufferWriteEnabled(FALSE);

		for (int i = 0; i < s_gizmo.cmd_count; i++)
		{
			const gizmo_cmd& cmd = s_gizmo.cmds[i];
			const gizmo_vec2* p = s_gizmo.points + cmd.first;

			switch (cmd.type)
			{
			case GIZMO_CMD_POLYGON: GizmoDrawPolygon(p, cmd.count, cmd.antialias != 0, cmd.color); break;
			case GIZMO_CMD_POLYLINE: GizmoDrawLine(p, cmd.count, cmd.closed != 0, cmd.color, cmd.thickness); break;
			case GIZMO_CMD_TEXT: GizmoDrawText(*p, cmd.text, cmd.color); break;
			}
		}

		zrenderer->SetZBufferWriteEnabled(oldWrite);
		zrenderer->SetZBufferCompare(oldCompare);
		zrenderer->SetAlphaBlendSource(oldSource);
		zrenderer->SetAlphaBlendFunc(oldFunc);
	}
}
