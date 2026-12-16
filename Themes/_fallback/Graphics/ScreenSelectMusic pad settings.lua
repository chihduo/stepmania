-- The wheel owns the draft and input. The theme only presents that draft.
local function str(key) return THEME:GetString("ScreenSelectMusic", "Pad"..key) end
local palette = THEME:GetMetric("ScreenSelectMusic", "PadSettingsColors")
local function box(x, y, w, h, fill, bottom)
	return Def.Quad{ InitCommand=function(self)
		self:xy(x,y):zoomto(w,h):diffuse(fill)
		if bottom then self:diffusebottomedge(bottom) end
	end }
end
local function label(x, y, size, width, align, value, fill)
	return LoadFont("Common Normal") .. {
		InitCommand=function(self)
			self:xy(x,y):zoom(size):maxwidth(width/size):halign(align):shadowlength(0)
			self:settext(value or ""):diffuse(fill or palette.text)
		end
	}
end

local card = Def.ActorFrame{
	InitCommand=function(self)
		self:zoom(math.min(1.32,(SCREEN_WIDTH-24)/440,(SCREEN_HEIGHT-24)/374))
	end,
	box(0,0,440,374,palette.background),
	box(0,-154,440,66,palette.header or palette.background,palette.headerEnd),
	box(0,palette.header and -122 or -185,440,3,palette.trim or palette.accent),
	label(-198,-158,.92,280,0,str("Title")),
	label(198,-158,.69,100,1,nil,palette.accent) .. {
		PadSettingsCommand=function(self,p) self:settext(string.format("%.2fx",p.Rate)) end
	},
	label(-198,-133,.63,397,0,nil,palette.muted) .. {
		PadSettingsCommand=function(self,p) self:settext(p.Song.."   /   "..p.Source) end
	},
	label(-198,8,.62,100,0,str("Output"),palette.muted),
	label(198,8,.71,290,1,nil,palette.accent) .. {
		PadSettingsCommand=function(self,p) self:settext(p.Name) end
	},
	label(0,166,.54,410,.5,str("Keys"),palette.muted)
}

local function setting(index, y, field)
	local function arrow(x, text, limit)
		return label(x,0,.83,25,.5,text) .. {
			PadSettingsCommand=function(self,p) self:diffusealpha(p[field] == limit and .22 or 1) end
		}
	end
	return Def.ActorFrame{
		InitCommand=function(self) self:y(y) end,
		box(0,0,404,47,palette.row) .. {
			PadSettingsCommand=function(self,p)
				self:diffuse(p.Focus == index and palette.selected or palette.row)
			end
		},
		box(-201,0,3,47,palette.accent) .. {
			PadSettingsCommand=function(self,p) self:visible(p.Focus == index) end
		},
		label(-186,-8,.70,255,0,str(field)),
		label(-186,10,.54,255,0,nil,palette.muted) .. {
			PadSettingsCommand=function(self,p)
				-- Each four-second window can also fit at most four one-second caps.
				local cap = field == "Sustained" and 4 * math.min(p.Sustained, p.Burst)
					or math.min(p.Burst, 4 * p.Sustained)
				self:settext(cap == 1 and str("SingleBurstCap") or string.format(str(field.."Cap"),cap))
			end
		},
		arrow(96,"<",1),
		label(140,0,1.0,48,.5,nil,palette.value) .. {
			PadSettingsCommand=function(self,p) self:settext(p[field]) end
		},
		arrow(184,">",10)
	}
end

card[#card+1] = setting(1,-92,"Sustained")
card[#card+1] = setting(2,-40,"Burst")
local function action(index, y, title)
	return Def.ActorFrame{
		InitCommand=function(self) self:y(y) end,
		box(0,0,404,34,palette.row) .. {
			PadSettingsCommand=function(self,p) self:diffuse(p.Focus == index and palette.action or palette.row) end
		},
		label(0,0,.72,380,.5,str(title)) .. {
			PadSettingsCommand=function(self,p) self:diffuse(p.Focus == index and palette.actionText or palette.text) end
		}
	}
end
card[#card+1] = action(3,48,"Preview")
card[#card+1] = action(4,88,"GenerateOnly")
card[#card+1] = action(5,128,"Cancel")

return Def.ActorFrame{
	InitCommand=function(self) self:xy(SCREEN_CENTER_X,SCREEN_CENTER_Y) end,
	box(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,palette.scrim),
	card
}
