local c;
local player = Var "Player";
local function ShowProtiming()
  if GAMESTATE:IsDemonstration() then
    return false
  else
    return GetUserPrefB("UserPrefProtiming" .. ToEnumShortString(player));
  end
end;
local bShowProtiming = ShowProtiming();
local ProtimingWidth = 240;
local function MakeAverage( t )
	local sum = 0;
	for i=1,#t do
		sum = sum + t[i];
	end
	return sum / #t
end

local tTotalJudgments = {};

local JudgeCmds = {
	TapNoteScore_W1 = THEME:GetMetric( "Judgment", "JudgmentW1Command" );
	TapNoteScore_W2 = THEME:GetMetric( "Judgment", "JudgmentW2Command" );
	TapNoteScore_W3 = THEME:GetMetric( "Judgment", "JudgmentW3Command" );
	TapNoteScore_W4 = THEME:GetMetric( "Judgment", "JudgmentW4Command" );
	TapNoteScore_W5 = THEME:GetMetric( "Judgment", "JudgmentW5Command" );
	TapNoteScore_Miss = THEME:GetMetric( "Judgment", "JudgmentMissCommand" );
};

local ProtimingCmds = {
	TapNoteScore_W1 = THEME:GetMetric( "Protiming", "ProtimingW1Command" );
	TapNoteScore_W2 = THEME:GetMetric( "Protiming", "ProtimingW2Command" );
	TapNoteScore_W3 = THEME:GetMetric( "Protiming", "ProtimingW3Command" );
	TapNoteScore_W4 = THEME:GetMetric( "Protiming", "ProtimingW4Command" );
	TapNoteScore_W5 = THEME:GetMetric( "Protiming", "ProtimingW5Command" );
	TapNoteScore_Miss = THEME:GetMetric( "Protiming", "ProtimingMissCommand" );
};

local AverageCmds = {
	Pulse = THEME:GetMetric( "Protiming", "AveragePulseCommand" );
};
local TextCmds = {
	Pulse = THEME:GetMetric( "Protiming", "TextPulseCommand" );
};

local TNSFrames = {
	TapNoteScore_W1 = 0;
	TapNoteScore_W2 = 1;
	TapNoteScore_W3 = 2;
	TapNoteScore_W4 = 3;
	TapNoteScore_W5 = 4;
	TapNoteScore_Miss = 5;
};

local laneTimingZoom = 1.2;
local laneTimingPeakZoom = laneTimingZoom * 1.1;
local laneTimingGap = 8; -- Includes the outline/shadow between adjacent labels.
local laneTiming = Def.ActorFrame {
	Name = "LaneTiming";
};
for column = 1, GAMESTATE:GetCurrentStyle():ColumnsPerPlayer() do
	laneTiming[#laneTiming+1] = LoadFont("Common Condensed") .. {
		Name = "TimingOffset" .. column;
		Text = "";
		InitCommand=cmd(visible,false;zoom,laneTimingZoom;shadowlength,2;strokecolor,Color("Outline"));
	};
end

local function PositionLaneTiming(root, actor, column)
	local playerState = GAMESTATE:GetPlayerState(player);
	local playerOptions = playerState:GetPlayerOptions("ModsLevel_Current");
	local mini = playerOptions:Mini();
	local fieldZoom = 1 - mini * 0.5;
	local rootZoomX = root:GetZoomX();
	local rootZoomY = root:GetZoomY();
	if math.abs(rootZoomX) < 0.001 then rootZoomX = 1 end
	if math.abs(rootZoomY) < 0.001 then rootZoomY = 1 end

	-- ArrowEffects follows per-column transforms and style spacing.  Convert its
	-- player-relative receptor position into the judgment actor's local space.
	local receptorX = ArrowEffects.GetXPos(playerState, column, 0) * fieldZoom;
	local receptorY = ArrowEffects.GetYPos(playerState, column, 0) * fieldZoom;
	local standardY = THEME:GetMetric("Player", "ReceptorArrowsYStandard");
	local reverseY = THEME:GetMetric("Player", "ReceptorArrowsYReverse");
	local receptorMiddle = (standardY + reverseY) / 2;
	local reversePercent = playerOptions:GetReversePercentForColumn(column - 1);
	-- The Lower preset moves the arrows down. Keep the upscroll labels on the
	-- Normal row under the score bar while still following per-lane effects.
	local presetDrop = math.max(0, standardY - GetTapPosition("Standard", "Normal"));
	local outsideOffset = reversePercent > 0.5 and 52 or -52 - presetDrop;

	-- Reserve a lane-width slot even at the pulse's largest zoom. Only compress
	-- long strings horizontally; retain the enlarged height for readability.
	local spacing = math.huge;
	for other = 1, GAMESTATE:GetCurrentStyle():ColumnsPerPlayer() do
		if other ~= column then
			local otherX = ArrowEffects.GetXPos(playerState, other, 0) * fieldZoom;
			spacing = math.min(spacing, math.abs(otherX - receptorX));
		end
	end
	local maxWidth = spacing == math.huge and 90
		or math.max(1, spacing - laneTimingGap) / math.abs(rootZoomX) / laneTimingPeakZoom;
	actor:maxwidth(maxWidth);

	actor:x((receptorX - root:GetX()) / rootZoomX);
	-- Put the baseline beyond the receptor, opposite the incoming note stream.
	actor:y((receptorMiddle + receptorY + outsideOffset - root:GetY()) / rootZoomY);
end

local t = Def.ActorFrame {};
t[#t+1] = Def.ActorFrame {
	Name = "JudgmentFeedback";
	laneTiming;
	LoadActor(THEME:GetPathG("Judgment","Normal")) .. {
		Name="Judgment";
		InitCommand=cmd(pause;visible,false);
		OnCommand=THEME:GetMetric("Judgment","JudgmentOnCommand");
		ResetCommand=cmd(finishtweening;stopeffect;visible,false);
	};
	LoadFont("Common Condensed") .. {
		Name="ProtimingDisplay";
		Text="";
		InitCommand=cmd(visible,false);
		OnCommand=THEME:GetMetric("Protiming","ProtimingOnCommand");
		ResetCommand=cmd(finishtweening;stopeffect;visible,false);
	};
	LoadFont("Common Condensed") .. {
		Name="ProtimingAverage";
		Text="";
		InitCommand=cmd(visible,false);
		OnCommand=THEME:GetMetric("Protiming","AverageOnCommand");
		ResetCommand=cmd(finishtweening;stopeffect;visible,false);
	};
	LoadFont("Common Condensed") .. {
		Name="TextDisplay";
		Text=THEME:GetString("Protiming","MS");
		InitCommand=cmd(visible,false);
		OnCommand=THEME:GetMetric("Protiming","TextOnCommand");
		ResetCommand=cmd(finishtweening;stopeffect;visible,false);
	};
	Def.Quad {
		Name="ProtimingGraphBG";
		InitCommand=cmd(visible,false;y,32;zoomto,ProtimingWidth,16);
		ResetCommand=cmd(finishtweening;diffusealpha,0.8;visible,false);
		OnCommand=cmd(diffuse,Color("Black");diffusetopedge,color("0.1,0.1,0.1,1");diffusealpha,0.8;shadowlength,2);
	};
	Def.Quad {
		Name="ProtimingGraphWindowW3";
		InitCommand=cmd(visible,false;y,32;zoomto,ProtimingWidth-4,16-4);
		ResetCommand=cmd(finishtweening;diffusealpha,1;visible,false);
		OnCommand=cmd(diffuse,GameColor.Judgment["JudgmentLine_W3"]);
	};
	Def.Quad {
		Name="ProtimingGraphWindowW2";
		InitCommand=cmd(visible,false;y,32;zoomto,scale(PREFSMAN:GetPreference("TimingWindowSecondsW2"),0,PREFSMAN:GetPreference("TimingWindowSecondsW3"),0,ProtimingWidth-4),16-4);
		ResetCommand=cmd(finishtweening;diffusealpha,1;visible,false);
		OnCommand=cmd(diffuse,GameColor.Judgment["JudgmentLine_W2"]);
	};
	Def.Quad {
		Name="ProtimingGraphWindowW1";
		InitCommand=cmd(visible,false;y,32;zoomto,scale(PREFSMAN:GetPreference("TimingWindowSecondsW1"),0,PREFSMAN:GetPreference("TimingWindowSecondsW3"),0,ProtimingWidth-4),16-4);
		ResetCommand=cmd(finishtweening;diffusealpha,1;visible,false);
		OnCommand=cmd(diffuse,GameColor.Judgment["JudgmentLine_W1"]);
	};
	Def.Quad {
		Name="ProtimingGraphUnderlay";
		InitCommand=cmd(visible,false;y,32;zoomto,ProtimingWidth-4,16-4);
		ResetCommand=cmd(finishtweening;diffusealpha,0.25;visible,false);
		OnCommand=cmd(diffuse,Color("Black");diffusealpha,0.25);
	};
	Def.Quad {
		Name="ProtimingGraphFill";
		InitCommand=cmd(visible,false;y,32;zoomto,0,16-4;horizalign,left);
		ResetCommand=cmd(finishtweening;diffusealpha,1;visible,false);
		OnCommand=cmd(diffuse,Color("Red"));
	};
	Def.Quad {
		Name="ProtimingGraphAverage";
		InitCommand=cmd(visible,false;y,32;zoomto,2,7);
		ResetCommand=cmd(finishtweening;diffusealpha,0.85;visible,false);
		OnCommand=cmd(diffuse,Color("Orange");diffusealpha,0.85);
	};
	Def.Quad {
		Name="ProtimingGraphCenter";
		InitCommand=cmd(visible,false;y,32;zoomto,2,16-4);
		ResetCommand=cmd(finishtweening;diffusealpha,1;visible,false);
		OnCommand=cmd(diffuse,Color("White");diffusealpha,1);
	};
	InitCommand = function(self)
		c = self:GetChildren();
		TimingStats.Reset(player);
	end;

	JudgmentMessageCommand=function(self, param)
        -- Fix Player Combo animating when player successfully avoids a mine.
        local msgParam = param;
        MESSAGEMAN:Broadcast("TestJudgment",msgParam);
        --
		if param.Player ~= player then return end;
		if param.HoldNoteScore then return end;
		
		local iNumStates = c.Judgment:GetNumStates();
		local iFrame = TNSFrames[param.TapNoteScore];
		
		if not iFrame then return end
		if iNumStates == 12 then
			iFrame = iFrame * 2;
			if not param.Early then
				iFrame = iFrame + 1;
			end
		end
		

		local fTapNoteOffset = param.TapNoteOffset;
		if param.HoldNoteScore then
			fTapNoteOffset = 1;
		else
			fTapNoteOffset = param.TapNoteOffset; 
		end
		
		if param.TapNoteScore == 'TapNoteScore_Miss' then
			fTapNoteOffset = 1;
			bUseNegative = true;
		else
-- 			fTapNoteOffset = fTapNoteOffset;
			bUseNegative = false;
		end;
		
		if fTapNoteOffset ~= 1 then
			-- we're safe, you can push the values
			tTotalJudgments[#tTotalJudgments+1] = math.abs(fTapNoteOffset);
--~ 			tTotalJudgments[#tTotalJudgments+1] = bUseNegative and fTapNoteOffset or math.abs( fTapNoteOffset );
		end
		
		self:playcommand("Reset");

		c.Judgment:visible( true );
		c.Judgment:setstate( iFrame );
		JudgeCmds[param.TapNoteScore](c.Judgment);
		
		local showMeasuredTiming = bShowProtiming
			and param.TapNoteScore ~= 'TapNoteScore_Miss'
			and param.TapNoteOffset ~= nil
			and param.FirstTrack ~= nil;
		c.ProtimingDisplay:visible( false );
		c.ProtimingAverage:visible( false );
		c.TextDisplay:visible( false );

		if showMeasuredTiming then
			local signedMs = TimingStats.AddOffset(player, param.TapNoteOffset, param.Early);
			local column = param.FirstTrack + 1;
			local laneOffset = c.LaneTiming:GetChild("TimingOffset" .. column);
			if laneOffset then
				-- The engine applies the judgment transform to this frame's parent.
				PositionLaneTiming(self:GetParent(), laneOffset, column);
				laneOffset:settext(TimingStats.FormatOffset(signedMs));
				laneOffset:diffuse(TimingStats.GetDirectionColor(signedMs));
				(cmd(finishtweening;visible,true;diffusealpha,1;zoom,laneTimingPeakZoom;decelerate,0.05;zoom,laneTimingZoom;sleep,0.55;linear,0.15;diffusealpha,0))(laneOffset);
			end

			MESSAGEMAN:Broadcast("TimingStatsUpdated", { Player = player });
		end;
		
		
		
		if false then -- The compact text feedback replaces the old timing graph.
		c.ProtimingGraphBG:visible( bShowProtiming );
		c.ProtimingGraphUnderlay:visible( bShowProtiming );
		c.ProtimingGraphWindowW3:visible( bShowProtiming );
		c.ProtimingGraphWindowW2:visible( bShowProtiming );
		c.ProtimingGraphWindowW1:visible( bShowProtiming );
		c.ProtimingGraphFill:visible( bShowProtiming );
		c.ProtimingGraphFill:finishtweening();
		c.ProtimingGraphFill:decelerate(1/60);
-- 		c.ProtimingGraphFill:zoomtowidth( clamp(fTapNoteOffset * 188,-188/2,188/2) );
		c.ProtimingGraphFill:zoomtowidth( clamp(
				scale(
				fTapNoteOffset,
				0,PREFSMAN:GetPreference("TimingWindowSecondsW3"),
				0,(ProtimingWidth-4)/2),
			-(ProtimingWidth-4)/2,(ProtimingWidth-4)/2)
		);
		c.ProtimingGraphAverage:visible( bShowProtiming );
		c.ProtimingGraphAverage:zoomtowidth( clamp(
				scale(
				MakeAverage( tTotalJudgments ),
				0,PREFSMAN:GetPreference("TimingWindowSecondsW3"),
				0,ProtimingWidth-4),
			0,ProtimingWidth-4)
		);
-- 		c.ProtimingGraphAverage:zoomtowidth( clamp(MakeAverage( tTotalJudgments ) * 1880,0,188) );
		c.ProtimingGraphCenter:visible( bShowProtiming );
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphBG);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphUnderlay);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphWindowW3);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphWindowW2);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphWindowW1);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphFill);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphAverage);
		(cmd(sleep,2;linear,0.5;diffusealpha,0))(c.ProtimingGraphCenter);
		end;
	end;

};


return t;
