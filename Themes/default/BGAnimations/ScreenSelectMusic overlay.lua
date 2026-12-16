local t = Def.ActorFrame {};

-- Sort order
t[#t+1] = Def.ActorFrame {
    InitCommand=cmd(x,SCREEN_RIGHT-290;y,SCREEN_TOP+49);
    OffCommand=cmd(linear,0.3;diffusealpha,0);
	LoadActor(THEME:GetPathG("", "_sortFrame"))  .. {
	    InitCommand=cmd(diffusealpha,0.9;zoom,1.5);
		OnCommand=function(self)
			self:diffuse(ColorMidTone(ScreenColor(SCREENMAN:GetTopScreen():GetName())));
		end
	};

    LoadFont("Common Condensed") .. {
            InitCommand=cmd(zoom,1;diffuse,color("#FFFFFF");diffusealpha,0.85;horizalign,left;addx,-115);
            OnCommand=cmd(queuecommand,"Set");
            ChangedLanguageDisplayMessageCommand=cmd(queuecommand,"Set");
            SetCommand=function(self)
                self:settext("SORT:");
                self:queuecommand("Refresh");
            end;
    };

    LoadFont("Common Condensed") .. {
          InitCommand=cmd(zoom,1;maxwidth,SCREEN_WIDTH;addx,115;diffuse,color("#FFFFFF");uppercase,true;horizalign,right;maxwidth,157);
          OnCommand=cmd(queuecommand,"Set");
          SortOrderChangedMessageCommand=cmd(queuecommand,"Set");
          ChangedLanguageDisplayMessageCommand=cmd(queuecommand,"Set");
          SetCommand=function(self)
               local sortorder = GAMESTATE:GetSortOrder();
               if sortorder then
					self:finishtweening();
					self:smooth(0.4);
					self:diffusealpha(0);
                    self:settext(SortOrderToLocalizedString(sortorder));
                    self:queuecommand("Refresh"):stoptweening():diffusealpha(0):smooth(0.3):diffusealpha(1)
				else
					self:settext("");
					self:queuecommand("Refresh");
               end
          end;
    };
};


t[#t+1] = LoadFont("Common Normal") .. {
	InitCommand=function(self)
		self:xy(SCREEN_RIGHT-16, SCREEN_BOTTOM-40):halign(1):zoom(0.45):shadowlength(1)
	end,
	OnCommand=function(self)
		local screen = SCREENMAN:GetTopScreen()
		if GAMESTATE:IsCourseMode() or not screen or not screen.GetFootnotesShortcut then
			self:settext("")
			return
		end
		local hint = screen:GetFootnotesShortcut() .. "  Dancer demo     " .. screen:GetPadShortcut() .. "  Pad version"
		hint = hint .. "     " .. THEME:GetString("ScreenSelectMusic", "PadSettingsHint")
		if #GAMESTATE:GetEnabledPlayers() == 1 then hint = "F10  Replays     " .. hint end
		self:maxwidth((SCREEN_WIDTH - 32) / self:GetZoom()):settext(hint)
	end,
}

t[#t+1] = Def.ActorFrame {
	InitCommand=function(self) self:xy(SCREEN_RIGHT-12, SCREEN_BOTTOM-69):visible(false) end,
	OnCommand=function(self) self:queuecommand("RefreshPad") end,
	PadVersionChangedMessageCommand=function(self) self:queuecommand("RefreshPad") end,
	CurrentStepsP1ChangedMessageCommand=function(self) self:queuecommand("RefreshPad") end,
	CurrentStepsP2ChangedMessageCommand=function(self) self:queuecommand("RefreshPad") end,
	RefreshPadCommand=function(self)
		local screen = SCREENMAN:GetTopScreen()
		local status = screen and screen.GetPadStatus and screen:GetPadStatus() or ""
		self:visible(status ~= "")
		local label = self:GetChild("Status")
		label:settext(status)
		self:GetChild("Background"):zoomto(label:GetZoomedWidth()+16, 23)
	end,
	Def.Quad {
		Name="Background",
		InitCommand=function(self) self:halign(1):diffuse(THEME:GetMetric("ScreenSelectMusic","PadStatusColor")) end,
	},
	LoadFont("Common Normal") .. {
		Name="Status",
		InitCommand=function(self)
			self:x(-8):halign(1):zoom(0.63):maxwidth((SCREEN_WIDTH-42)/0.63)
		end,
	},
}

return t